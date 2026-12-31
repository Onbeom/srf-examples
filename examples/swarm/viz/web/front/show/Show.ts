import { t } from 'srf-viz/i18n';
import type { Field } from '../field/Field.ts';
import type { Fleet } from '../fleet/Fleet.ts';
import { listen } from '../listen.ts';
import type { Flight } from '../orders/Order.ts';
import type { Orders } from '../orders/Orders.ts';
import type { SwarmHost } from '../SwarmHost.ts';
import { Check } from './Check.ts';
import { Drawing } from './Drawing.ts';
import type { Picture } from './drawings.ts';
import { Film } from './Film.ts';
import { LaunchButton } from './LaunchButton.ts';
import { Pictures } from './Pictures.ts';
import type { Preview } from './preview.ts';
import { sceneOf } from './scene.ts';
import { Timeline } from './Timeline.ts';

/** 드론쇼: 장면 만들기 (Film · Drawing) → 점검 (Check) → 이륙 (LaunchButton) → 시간표 (Timeline) */
export class Show {
  readonly page: HTMLElement;
  readonly drawing: Drawing;
  readonly timeline: Timeline;
  /** data-press 의 단추들 */
  readonly press: Record<string, () => void>;
  /** 조장들이 지금 날리는 것 */
  flights: Flight[] = [];
  private readonly check: Check;
  private readonly launch: LaunchButton;
  private readonly pictures: Pictures;

  constructor(private readonly host: SwarmHost, root: HTMLElement, private readonly fleet: Fleet, private readonly orders: Orders, private readonly field: Field) {
    const { window } = host;
    this.page = root.querySelector<HTMLElement>('.show-page')!;
    this.pictures = new Pictures(window.document);
    const film = new Film(host, this.page, this.pictures), check = this.check = new Check(this.page, fleet, orders, film);
    this.drawing = new Drawing(host, root.querySelector<HTMLElement>('.drawing-page')!, fleet, this.pictures);
    this.timeline = new Timeline(window, root, check, film);
    this.launch = new LaunchButton(window, this.page.querySelector<HTMLButtonElement>('.launch')!, () => check.launch());
    this.press = { ...film.press, ...this.drawing.press, ...this.timeline.press, 'fly-paper': () => this.now(this.drawing.paper), 'add-scene': () => film.add(this.drawing.paper) };
    listen<Flight[]>(host, 'swarm/plans', (told) => { if (Array.isArray(told)) this.flights = told, check.flights(told); });
    listen<Preview>(host, 'swarm/preview', (told) => check.heard(told));
  }

  /** 갖춰 둔 그림 하나를 바로 */
  fly(name: Picture) { this.now(this.pictures.picture(name)); }
  /** 누르고 있던 이륙을 버린다 */
  letGo() { this.launch.letGo(); }
  reach() { return this.check.reach(); }
  /** 0.2 초마다 */
  update() {
    if (!this.drawing.page.hidden) this.drawing.update();
    this.check.update(!this.page.hidden);
  }

  // 고른 것이 없으면 모두로
  private now(image: HTMLCanvasElement) {
    const { fleet, host } = this;
    if (!fleet.chosen().length) fleet.pick(fleet.drones.keys());
    const names = fleet.chosen(), scene = names.length ? sceneOf({ image, hold: 0, dots: {} }, names.length, fleet.middle(names)) : null;
    if (scene) this.orders.send(names, [scene], { speed: 2 }), this.field.look('audience', scene.points); else host.toast(names.length ? t('swarm.draw.too_little') : t('swarm.order.choose_first'));
  }
}
