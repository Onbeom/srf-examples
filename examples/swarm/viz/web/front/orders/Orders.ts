import { t } from 'srf-viz/i18n';
import type { Fleet } from '../fleet/Fleet.ts';
import type { SwarmHost } from '../SwarmHost.ts';
import type { Order, Scene } from './Order.ts';
import { block, near, rank, round } from './points.ts';

/** 다음 왼쪽 클릭이 하는 일 */
export type Mode = '' | 'move' | 'patrol';

/** 떼에게 보내는 것: swarm/order (명령 · 멈춤 · 이어 하기), swarm/check (날리지 않고 계산만) */
export class Orders {
  mode: Mode = '';
  /** 화면이 알아야 하는 것 */
  sent: (order: Order) => void = () => {};
  aimed: (at: number[], mode: Mode) => void = () => {};
  moded: (mode: Mode) => void = () => {};
  private count = 0;

  constructor(private readonly host: SwarmHost, private readonly fleet: Fleet) {}

  // 살아 있는 조장 모두에게, 정지는 아는 조장 모두에게: 잠깐 조용한 조장도 드론을 쥐고 있다 (위에서 고른 대상 ★ 하나에게만 가면, 그 조장이 죽었을 때 아무도 못 듣는다). 같은 명령은 조장들이 하나로 친다
  tell(topic: string, json: object, leaders: Iterable<string> = this.fleet.alive(), moves = false) {
    const to = [...leaders].map((name) => this.fleet.leaders.get(name)!.origin).filter(Boolean);
    if (!to.length) return this.host.toast(t('swarm.order.no_leader'));
    this.host.publishString([topic, ...to].join('\0'), JSON.stringify(json), { moves });
  }
  id() { return `${Date.now()}-${++this.count}-${Math.random().toString(36).slice(2, 7)}`; }
  order(json: Order) { this.tell('swarm/order', json, json.freeze ? this.fleet.leaders.keys() : undefined, !json.freeze); this.sent(json); }
  send(names: string[], scenes: Scene[], more: Partial<Order> = {}) {
    if (!names.length) return this.host.toast(t('swarm.order.choose_first'));
    this.order({ id: this.id(), units: names, scenes, ...more });
  }
  setMode(mode: Mode) { this.mode = mode; this.moded(mode); }

  hold(names: string[]) { if (names.length) this.order({ id: this.id(), units: names, freeze: true }); }
  moveTo(x: number, y: number) {
    const { mode } = this, names = this.fleet.chosen();
    if (!names.length) return this.host.toast(t('swarm.order.choose_first'));
    const c = this.fleet.middle(names);
    if (mode === 'patrol') this.go(names, [{ points: this.at(names, x - c[0], y - c[1]), hold: .5 }, { points: this.at(names, 0, 0), hold: .5 }], { loop: true, keep: true, speed: 2 });
    else this.go(names, [{ points: this.at(names, x - c[0], y - c[1]) }], { keep: true, speed: 2 });
    this.aimed([x, y, 0], mode);
    this.setMode('');
  }
  lift(dz: number) { const names = this.fleet.chosen(); if (names.length) this.go(names, [{ points: this.at(names, 0, 0, dz) }], { keep: true, speed: 1.5 }); }
  /** 제자리 위로 간 다음 내려앉는다 */
  home(names: string[]) {
    names = names.filter((n) => this.fleet.drones.get(n)!.home);
    const spots = names.map((n) => this.fleet.drones.get(n)!.home!);
    if (names.length) this.send(names, [{ points: spots.map((p) => round([p[0], p[1], 2])), hold: .5 }, { points: spots.map((p) => round([p[0], p[1], 0])) }], { speed: 2 });  // 어느 자리든: 짝을 정해 두면 길이 엇갈린다
  }
  /** 지금 있는 곳 아래로. 아래위로 겹친 것은 먼저 넓게 편다 */
  land() {
    const names = this.fleet.chosen();
    if (!names.length) return;
    const flat = this.at(names, 0, 0).map((p) => [p[0], p[1], 0]);
    if (near(flat) >= .61) return this.send(names, [{ points: flat }], { keep: true, speed: 1.5 });
    const c = this.fleet.middle(names), above = block(names.length, [c[0], c[1], 2]);
    this.send(names, [{ points: above, hold: .5 }, { points: above.map((p) => [p[0], p[1], 0]) }], { speed: 2 });
  }
  formation(kind: 'grid' | 'sphere' | 'geese') {
    const names = this.fleet.chosen(), n = names.length;
    if (!n) return this.host.toast(t('swarm.order.choose_first'));
    const c = this.fleet.middle(names), z = Math.max(2, c[2]);
    const points = kind === 'grid' ? block(n, [c[0], c[1], z]) : names.map((_, i) => {
      if (kind === 'geese') { const step = Math.ceil(i / 2) * (i % 2 ? 1 : -1); return [c[0] + step * .8, c[1] - Math.abs(step) * .7, z]; }
      const r = Math.max(1, .42 * Math.sqrt(n)), k = 1 - 2 * (i + .5) / n, a = i * 2.39996, flat = r * Math.sqrt(1 - k * k);
      return [c[0] + flat * Math.cos(a), c[1] + flat * Math.sin(a), Math.max(z, r + 1) + r * k];
    });
    this.send(names, [{ points: points.map(round) }], { speed: 2 });
  }
  /** 고른 드론이 그 줄 위에 설 자리 */
  rank(names: string[], a: number[], b: number[]) { return rank(names.length, a, b, Math.max(1, this.fleet.middle(names)[2])); }

  private at(names: string[], dx: number, dy: number, dz = 0) {
    const points = names.map((n) => { const { p } = this.fleet.drones.get(n)!; return [p[0] + dx, p[1] + dy, p[2] + dz]; }), up = Math.max(0, .3 - Math.min(...points.map((p) => p[2])));
    return points.map((p) => round([p[0], p[1], p[2] + up]));
  }
  // 날아가는 중이라 서로 가까우면 모양을 지킬 수 없다: 네모로 모은다
  private go(names: string[], scenes: Scene[], more?: Partial<Order>) {
    if (scenes.every((s) => near(s.points) >= .61)) return this.send(names, scenes, more);
    this.send(names, scenes.map((s) => ({ ...s, points: block(names.length, s.points.reduce((a, p) => a.map((v, i) => v + p[i] / names.length), [0, 0, 0])) })), { ...more, keep: false });
  }
}
