import { t } from 'srf-viz/i18n';
import { elementOf } from 'srf-viz/util';
import { FENCE } from '../field/Field.ts';
import type { Drone } from '../fleet/Drone.ts';
import { percent, type Fleet } from '../fleet/Fleet.ts';
import type { Flight } from '../orders/Order.ts';
import type { Orders } from '../orders/Orders.ts';
import { far } from '../orders/points.ts';
import { clock } from './clock.ts';
import type { Film } from './Film.ts';
import type { Plan, Preview, Seen } from './preview.ts';
import { sceneOf } from './scene.ts';

const CEILING = 25;  // m
export const SAFE = .45;  // m: 가는 길에서 가장 가까운 두 드론. 드론 반지름 0.16 의 2√2 배

/** 조장이 계산으로 날려 본 것 (swarm/check → swarm/preview) 과 점검표: 모두 통과해야 이륙한다 */
export class Check {
  plan: Plan | null = null;
  /** 그것이 떠 있으면 조장이 알려 준 계획 */
  flying: Flight | null = null;
  /** 미리 보던 것을 그만둔다 (playing: 저절로 가던 것도) */
  rewind: (playing: boolean) => void = () => {};
  private key = '';
  private asked = -1e9;
  private shown = '';
  private ready = false;

  constructor(private readonly page: HTMLElement, private readonly fleet: Fleet, private readonly orders: Orders, private readonly film: Film) {}

  /** 0.2 초마다. open: 쇼의 쪽이 열려 있다 */
  update(open: boolean) {
    const { fleet, film, orders } = this, names = fleet.chosen(), drone = (name: string) => fleet.drones.get(name)!;
    if (!open || this.flying) return this.draw(names);
    const key = names.join() + film.version, still = names.every((n) => drone(n).v < .5);
    // 떠 있는 드론은 바람에 흔들린다: 그보다 크게 움직였을 때만 다시 셈한다
    const { plan } = this, moved = !!plan && names.some((n, i) => plan.from[i] && far(drone(n).p, plan.from[i]) > .6);
    if (names.length && film.shots.length && (key !== this.key || (moved && still)) && performance.now() - this.asked > 400) {
      this.key = key; this.asked = performance.now(); this.rewind(false);
      const middle = fleet.middle(names), scenes = film.shots.map((one) => sceneOf(one, names.length, middle)), good = scenes.filter((s) => s !== null);
      const order = { id: orders.id(), units: names, scenes: good, loop: film.loop, speed: film.speed };
      this.plan = { id: order.id, order, from: names.map((n) => drone(n).p), refused: good.length < scenes.length ? t('swarm.draw.too_little') : '' };
      if (!this.plan.refused) orders.tell('swarm/check', order);
    }
    if (!names.length || !film.shots.length) this.plan = null, this.key = '';
    if (this.plan) this.plan.moved = moved;
    this.draw(names);
  }
  /** swarm/preview. 두 조장이 답한다: 먼저 온 것 */
  heard(told: Preview) {
    if (!this.plan || told.id !== this.plan.id || this.plan.seen || this.plan.refused) return;
    if (told.refused) return void (this.plan.refused = String(told.refused));
    const { order } = this.plan;
    this.plan.seen = {
      ...told,
      colors: told.legs.map((leg) => { const at = told.tracks[Math.min(told.tracks.length - 1, Math.ceil(leg.arrive / told.step))], s = order.scenes[leg.scene]; return order.units.map((_, i) => { let best = 0, d = 1e9; s.points.forEach((p, j) => { const e = far(p, [at[3 * i], at[3 * i + 1], at[3 * i + 2]]); if (e < d) d = e, best = j; }); return s.colors![best]; }); }),
      near: Math.min(...told.nearest),
      fast: Math.max(...told.fastest),
      out: Math.max(...told.tracks.flatMap((row) => row.map((v, i) => (i % 3 === 2 ? v - CEILING : Math.abs(v) - FENCE)))),
    };
  }
  /** swarm/plans */
  flights(list: Flight[]) { this.flying = (this.plan?.seen && list.find((p) => p.id === this.plan!.id)) || null; if (this.flying) this.rewind(true); }
  launch() { if (this.ready && !this.flying) this.rewind(false), this.orders.order(this.plan!.order); }
  /** 멈춤 · 이어 하기 */
  pause() { const f = this.flying; if (f) this.orders.tell('swarm/order', { [f.paused ? 'resume' : 'pause']: f.id }, undefined, Boolean(f.paused)); }
  /** 점검한 쇼가 지나는 곳 */
  reach() { const { plan } = this; return plan?.seen ? plan.seen.legs.flatMap((l) => plan.order.scenes[l.scene].points) : []; }

  private draw(names: string[]) {
    const { fleet, plan } = this, { drones } = fleet, seen = plan?.seen, of = (n: string): Drone => drones.get(n)!, bad = names.filter((n) => fleet.level(n, of(n))), spare = fleet.alive().length;
    const wait = plan && !plan.refused ? '…' : '–', number = (what: SrfViz.Said, good: (s: Seen) => boolean, text: (s: Seen) => string): [number, SrfViz.Said, string] => [seen && good(seen) ? 0 : 2, what, seen ? text(seen) : wait];
    const cells = names.map((n) => of(n).battery).filter((v) => v !== null), least = cells.length && cells.length === names.length ? Math.min(...cells) : null, needs = .15 + (plan?.order.loop ? .15 : (seen?.duration ?? 0) / 600);  // 10 분에 다 쓴다고 넉넉히 보고 15 % 를 남긴다
    const rows: [number, SrfViz.Said, string][] = [
      [names.length && !bad.length ? 0 : 2, t('swarm.show.drones_ready'), `${names.length - bad.length} / ${names.length}`],
      [least === null ? 1 : least >= needs ? 0 : 2, t('swarm.show.battery', Math.ceil(needs * 100)), percent(least)],
      [spare > 1 ? 0 : spare ? 1 : 2, t('swarm.show.leaders_ready'), `${spare}`],
      [seen && !plan!.moved ? 0 : 2, t('swarm.show.flown_by_sum'), plan?.refused ? '✕' : seen ? clock(seen.duration) : wait],
      number(t('swarm.show.nearest', SAFE), (s) => s.near >= SAFE, (s) => `${s.near.toFixed(2)} m`),
      number(t('swarm.show.fastest', 3), (s) => s.fast <= 3, (s) => `${s.fast.toFixed(1)} m/s`),
      number(t('swarm.show.inside', FENCE, CEILING), (s) => s.out <= 0, (s) => (s.out <= 0 ? '✓' : `+${s.out.toFixed(1)} m`)),
    ];
    const key = JSON.stringify([rows, plan?.refused]);
    this.ready = rows.every((r) => r[0] < 2);
    this.page.querySelector<HTMLButtonElement>('.launch')!.disabled = !this.ready || !!this.flying;
    if (key === this.shown) return;
    this.shown = key;
    if (plan?.refused) rows.push([2, plan.refused, '']);
    const element = elementOf(this.page.ownerDocument);
    this.page.querySelector('.sw-check')!.replaceChildren(...rows.map(([level, what, value]) => { const row = element('div'); row.dataset.level = String(level); row.append(element('i', '', ['✓', '!', '✕'][level]), element('span', '', what)); if (value) row.append(element('b', 'sw-num', value)); return row; }));
  }
}
