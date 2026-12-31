import { tr } from 'srf-viz/i18n';
import { listen } from '../listen.ts';
import type { Flight } from '../orders/Order.ts';
import { far } from '../orders/points.ts';
import type { SwarmHost } from '../SwarmHost.ts';
import type { Drone } from './Drone.ts';

export const TOUCH = .35;  // m: 몸이 닿기 직전 (반지름 0.16)
export const LOW = .3, EMPTY = .15;  // 남은 배터리
export const percent = (v: number | null) => (v === null ? '–' : `${Math.floor(v * 100)}%`);

interface Unit { p?: number[]; goal?: number[] | null; home?: number[]; age?: number; light?: number[] | null; led?: number[] | null; battery?: number | null; voltage?: number | null }
interface Command { leader: string; units?: Record<string, Unit> }

/** 드론 · 조장 · 고른 것. 보기는 조장이 0.1 초마다 말하는 실제 자리 (swarm/command) 다 */
export class Fleet {
  readonly drones = new Map<string, Drone>();
  /** 한 번이라도 들었거나 계획에 있는 드론: 끊겨 안 보여도 모두 정지에는 든다. 돌아와서 옛 계획을 이어 날지 않게 */
  readonly known = new Set<string>();
  readonly leaders = new Map<string, { origin: string; when: number; rate: number }>();
  readonly groups: Record<string, string[]> = {};
  selected = new Set<string>();
  hover = '';
  close: { pair: string[] } | null = null;
  gap = 99;

  constructor(host: SwarmHost) {
    listen<Command>(host, 'swarm/command', (told, origin) => this.hear(told, origin));
    listen<Flight[]>(host, 'swarm/plans', (told) => { if (Array.isArray(told)) for (const { units } of told) for (const name of units) this.known.add(name); });  // 화면을 열기 전에 끊긴 드론도
  }

  /** [수준, 말] */
  why(name: string, d: Drone): [number, string] {
    if (!d.leader) return [2, tr('swarm.state.no_leader')];
    if (d.age > 1) return [2, tr('swarm.state.silent')];
    if (this.close?.pair.includes(name)) return [2, tr('swarm.state.touching')];
    if (d.battery !== null && d.battery < EMPTY) return [2, tr('swarm.state.battery')];
    if (d.age > .5) return [1, tr('swarm.state.late')];
    if (d.dark && performance.now() - d.dark > 1000) return [1, tr('swarm.state.light')];
    if (d.battery !== null && d.battery < LOW) return [1, tr('swarm.state.battery')];
    if (d.error > .5) return [1, tr('swarm.state.off_course')];
    return [0, d.v > .1 ? tr('swarm.state.moving') : d.p[2] < (d.home?.[2] ?? .2) + .4 ? tr('swarm.state.on_ground') : tr('swarm.state.hovering')];
  }
  level(name: string, d: Drone) { return this.why(name, d)[0]; }
  alive() { return [...this.leaders].filter(([, l]) => performance.now() - l.when < 1000).map(([name]) => name); }
  pick(names: Iterable<string>, more = false) { this.selected = new Set([...(more ? this.selected : []), ...names]); }
  pickSquad(leader: string) { this.pick([...this.drones].filter(([, d]) => d.leader === leader).map(([name]) => name)); }
  chosen() { return [...this.selected].filter((name) => this.drones.has(name)).sort(); }
  middle(names: string[]) { const c = [0, 0, 0]; for (const n of names) this.drones.get(n)!.p.forEach((v, i) => { c[i] += v / names.length; }); return c; }

  private hear(told: Command, origin: string) {
    const { drones, leaders } = this;
    const now = performance.now(), leader = leaders.get(told.leader);
    leaders.set(told.leader, { origin, when: now, rate: leader ? leader.rate * .9 + 100 / Math.max(1, now - leader.when) : 10 });
    for (const [name, unit] of Object.entries(told.units || {})) {
      if (!Array.isArray(unit.p)) continue;
      this.known.add(name);
      let d = drones.get(name);
      if (!d) drones.set(name, d = { p: unit.p, v: 0, led: null, asked: null, battery: null, voltage: null, dark: 0, goal: null, home: null, leader: '', age: 0, when: 0, trail: [], error: 0 });
      const mine = 'goal' in unit;
      if (!mine && now - d.when < 400) continue;  // 그 드론의 조장이 하는 말이 먼저다
      const past = d.trail.at(-10) || d.trail[0];
      if (past) d.v = far(unit.p, past) / Math.max(.1, (now - past.when) / 1000);
      Object.assign(d, { p: unit.p, age: unit.age ?? 0, home: unit.home || d.home, goal: mine ? unit.goal : null, led: mine ? unit.light : null, asked: mine ? unit.led : null, battery: mine ? unit.battery ?? null : null, voltage: mine ? unit.voltage ?? null : null, leader: mine ? told.leader : '' });
      if (mine) d.when = now;
      const { led, asked } = d;
      d.dark = led && asked && Math.max(...led.map((v, i) => Math.abs(v - asked[i]))) > .25 ? d.dark || now : 0;  // 시킨 색이 안 나온다 (색이 바뀌는 동안의 늦음은 1 초까지 봐준다)
      d.error = d.goal ? far(d.p, d.goal) : 0;
      d.trail.push(Object.assign(unit.p.slice(), { when: now })); if (d.trail.length > 25) d.trail.shift();
    }
  }

  /** 0.2 초마다: 말이 끊긴 드론, 가장 가까운 짝 */
  watch() {
    const { drones } = this, now = performance.now(), list = [...drones];
    for (const [name, d] of list) { if (now - d.when > 600) Object.assign(d, { leader: '', goal: null, error: 0, led: null, asked: null, battery: null, voltage: null, dark: 0, v: 0 }); if (this.alive().length && now - (d.trail.at(-1)?.when ?? d.when) > 5000) drones.delete(name); }
    this.gap = 99; this.close = null;
    for (let i = 0; i < list.length; i++) for (let j = 0; j < i; j++) { const d = far(list[i][1].p, list[j][1].p); if (d < this.gap) this.gap = d, this.close = d < TOUCH ? { pair: [list[i][0], list[j][0]] } : null; }
  }
}
