// <swarm-console>: 떼의 관제 화면
//   위: 조장 · 전체 숫자 · 모두 정지   왼쪽: 드론마다의 상태   가운데: 3D 마당과 쇼의 시간표   오른쪽: 명령 · 그림 · 쇼 · 기록
import { elementDefine, eventClickDelegateLight, onConnectedAfter, onConnectedBody } from '@dooboostore/simple-web-component';
import { say, t, tr } from 'srf-viz/i18n';
import { Field } from './field/Field.ts';
import { FieldHand } from './field/FieldHand.ts';
import { SmallMap } from './field/SmallMap.ts';
import { Fleet } from './fleet/Fleet.ts';
import { Orders } from './orders/Orders.ts';
import { FleetList } from './screen/FleetList.ts';
import { HeldButtons } from './screen/HeldButtons.ts';
import { Keys } from './screen/Keys.ts';
import { LogPage } from './screen/LogPage.ts';
import { OrdersPage } from './screen/OrdersPage.ts';
import { PAGES, Pages } from './screen/Pages.ts';
import { TopTiles } from './screen/TopTiles.ts';
import type { Picture } from './show/drawings.ts';
import { drawingPage, showPage, timeline } from './show/pages.ts';
import { Show } from './show/Show.ts';
import { STYLE } from './style.ts';
import type { SwarmHost } from './SwarmHost.ts';

const VIEWS = ['slant', 'audience', 'top'] as const, LAYERS = ['trails', 'goals', 'homes', 'squads', 'names'] as const;
const LAYERS_OFF = ['names'];
// 명령 단추: [이름, 그림, 열쇠]
const FLYING = [['move', '➜', 'M'], ['patrol', '⇄', 'P'], ['stop', '■', 'S'], ['home', '⌂', 'H'], ['up', '▲', 'R'], ['down', '▼', 'F'], ['land', '⤓', 'L']];
const FORMATION = [['grid', '▦', 'G'], ['sphere', '●', 'O'], ['geese', '∧', 'V']];
const PICTURES: [Picture, string][] = [['heart', '♥'], ['star', '★'], ['smile', '☺'], ['rocket', '▲'], ['ring', '◯'], ['wave', '≈'], ['tree', '🎄'], ['santa', '🎅'], ['rudolph', '🦌'], ['gift', '🎁']];

const card = (list: string[][]) => `<div class="sw-grid">${list.map(([name, icon, key]) => `<button type="button" data-press="${name}" data-needs>${icon}<span>${t(`swarm.order.${name}`)}</span>${key ? `<kbd>${key}</kbd>` : ''}</button>`).join('')}</div>`;
const tile = (name: string) => `<div class="sw-tile" data-tile="${name}"><small>${t(`swarm.top.${name}`)}</small><b class="sw-num">–</b></div>`;

export interface SwarmConsole extends HTMLElement {
  host: SwarmHost;
  /** 탭이 보인다 · 떠났다 */
  show(on: boolean): void;
}

export default (w: Window & typeof globalThis) => {
  const tagName = 'swarm-console';
  if (w.customElements.get(tagName)) return tagName;

  @elementDefine(tagName, { window: w })
  class SwarmConsoleImpl extends w.HTMLElement implements SwarmConsole {
    host!: SwarmHost;
    private press: Record<string, () => void> = {};
    private shown = false;
    private frame = 0;
    private keys?: Keys;
    private held?: HeldButtons;
    /** 화면을 한 번 그린다 */
    private draw = () => {};
    /** 쥐고 있던 것 (누르던 이륙 · 단추, 긋던 줄, 이동 · 순찰 모드) 을 버린다: 그 뒤에 손을 떼거나 마당을 눌러도 아무것도 안 나간다 */
    private letGo = () => {};
    private give = (_files: Iterable<File>) => false;

    @onConnectedBody
    render() {
      return `
        <style>swarm-console { display: contents; }${STYLE}</style>
        <div class="sw">
          <div class="sw-top">
            ${['ready', 'gap', 'error', 'age', 'battery'].map(tile).join('')}
            <div class="gap"></div>
            <div class="acts"><button type="button" class="top-home" data-press="home-all">${t('swarm.top.home_all')}</button><button type="button" class="stop" data-press="stop-all">${t('swarm.top.stop_all')}</button></div>
          </div>
          <div class="sw-left">
            <div class="sw-find"><input type="text"><button type="button" data-press="all">${t('swarm.fleet.all')}</button></div>
            <div class="sw-filter">${['every', 'warnings', 'errors'].map((name, i) => `<button type="button" data-press="least-${i}"${i ? '' : ' class="on"'}>${t(`swarm.fleet.${name}`)}</button>`).join('')}</div>
            <div class="sw-row head"><span></span><span>#</span>${['state', 'height', 'speed', 'error'].map((name) => `<span>${t(`swarm.fleet.${name}`)}</span>`).join('')}<span>🔋</span></div>
            <div class="sw-rows"></div>
          </div>
          <div class="sw-mid">
            <div class="sw-field">
              <canvas></canvas>
              <canvas class="sw-map" width="296" height="296"></canvas>
              <div class="sw-over" style="left:10px;top:10px">${VIEWS.map((name) => `<button type="button" data-press="look-${name}">${t(`swarm.view.${name}`)}</button>`).join('')}</div>
              <div class="sw-over layers" style="right:10px;top:10px">${LAYERS.map((name) => `<button type="button" data-press="layer-${name}"${LAYERS_OFF.includes(name) ? '' : ' class="on"'}>${t(`swarm.view.${name}`)}</button>`).join('')}</div>
              <div class="sw-hint"></div>
              <div class="sw-tip">${['select', 'move', 'rank', 'camera'].map((name) => `<div>${t(`swarm.view.help_${name}`)}</div>`).join('')}</div>
            </div>
            ${timeline()}
          </div>
          <div class="sw-right">
            <div class="sw-tabs">${PAGES.map((name) => `<button type="button" data-press="page-${name}"${name === 'fleet' ? ' class="only-small"' : ''}>${t(`swarm.card.${name}`)}</button>`).join('')}</div>
            <div class="sw-page control">
              <div><h4 class="selection">${t('swarm.card.selection')}</h4><div class="sw-groups"><button type="button" data-press="all">${t('swarm.fleet.all')}</button><button type="button" data-press="none">${t('swarm.order.none')}</button></div><div class="sw-facts sw-num"></div></div>
              <div><h4>${t('swarm.card.groups')}</h4><div class="sw-groups groups"></div></div>
              <div><h4>${t('swarm.card.flying')}</h4>${card(FLYING)}</div>
              <div><h4>${t('swarm.card.formation')}</h4>${card(FORMATION)}</div>
              <div><h4>${t('swarm.card.pictures')}</h4>${card(PICTURES)}<button type="button" class="sw-drop" data-press="my-picture"><b>${t('swarm.draw.mine')}</b><span class="sw-dim">${t('swarm.draw.mine_how')}</span></button></div>
            </div>
            ${drawingPage()}
            ${showPage()}
            <div class="sw-page log-page"><div class="sw-log"></div></div>
          </div>
        </div>
      `;
    }

    @eventClickDelegateLight('[data-press]')
    onPress(event: MouseEvent) {
      const button = (event.target as HTMLElement).closest<HTMLElement>('[data-press]')!;
      if (this.held?.hears(button, event)) this.press[button.dataset.press!]?.();
    }

    show(on: boolean) {
      this.shown = on;
      if (this.keys) this.watch(on);
    }

    // 듣기와 0.2 초마다의 셈은 처음부터 끝까지, 그리기와 열쇠는 보이는 동안만
    @onConnectedAfter
    start() {
      const { host } = this, get = <T extends HTMLElement = HTMLElement>(selector: string) => this.querySelector<T>(selector)!;
      const root = get('.sw'), left = get('.sw-left'), hint = get('.sw-hint'), canvas = get<HTMLCanvasElement>('.sw-field > canvas');
      const fleet = new Fleet(host), orders = new Orders(host, fleet), log = new LogPage(host, get('.sw-log'), fleet);
      const field = new Field(w, canvas, fleet), hand = new FieldHand(canvas, field, fleet, orders), map = new SmallMap(get<HTMLCanvasElement>('.sw-map'), field, fleet, orders);
      const show = new Show(host, root, fleet, orders, field), pages = new Pages(root);
      const tiles = new TopTiles(get('.sw-top'), fleet), list = new FleetList(left, fleet), control = new OrdersPage(get('.control'), fleet, show);
      say(get('.stop'), t('swarm.top.stop_all_tip'), 'title');

      orders.sent = (order) => log.add(0, tr('swarm.log.sent', order.units.length, order.scenes?.length ?? 0), order, order.units);
      orders.aimed = (at, mode) => field.mark(at, mode === 'patrol' ? '#57d0ff' : '#60ff96');
      orders.moded = (mode) => { for (const name of ['move', 'patrol']) get(`[data-press="${name}"]`).classList.toggle('on', mode === name); say(hint, mode === 'move' ? t('swarm.order.move_tip') : mode === 'patrol' ? t('swarm.order.patrol_tip') : ''); };

      const held = this.held = new HeldButtons(root);
      this.letGo = () => { show.letGo(); hand.letGo(); held.letGo(); orders.setMode(''); };
      const stop = (names: string[]) => { try { orders.hold(names); } finally { this.letGo(); } };  // 정지가 먼저 나간다
      const act: Record<string, () => void> = {
        move: () => orders.setMode('move'), patrol: () => orders.setMode('patrol'), stop: () => stop(fleet.chosen()), home: () => orders.home(fleet.chosen()), up: () => orders.lift(1), down: () => orders.lift(-1), land: () => orders.land(),
        grid: () => orders.formation('grid'), sphere: () => orders.formation('sphere'), geese: () => orders.formation('geese'),
        all: () => fleet.pick(fleet.drones.keys()), none: () => { orders.setMode(''); fleet.pick([]); }, 'stop-all': () => stop([...fleet.known]),
      };
      this.press = {
        ...act, ...show.press, ...pages.press, ...list.press,
        'home-all': () => orders.home([...fleet.drones.keys()]),
        'my-picture': () => { pages.open('mine'); show.press['choose-picture'](); },
        ...Object.fromEntries(PICTURES.map(([name]) => [name, () => show.fly(name)])),
        ...Object.fromEntries(VIEWS.map((name) => [`look-${name}`, () => field.look(name, show.reach())])),
        ...Object.fromEntries(LAYERS.map((name) => [`layer-${name}`, () => { field.layers[name] = !field.layers[name]; get(`[data-press="layer-${name}"]`).classList.toggle('on', field.layers[name]); }])),
      };
      this.keys = new Keys(w, field, fleet, { a: act.all, escape: act.none, ' ': act['stop-all'], ...Object.fromEntries([...FLYING, ...FORMATION].map(([name, , key]) => [key.toLowerCase(), act[name]])) }, () => list.focus());

      // 관객이 보고 싶다는 그림: 어디든 끌어다 놓거나 붙여넣는다
      this.give = (files) => { const file = [...files].find((f) => f.type.startsWith('image/')); if (file) pages.open('mine'), show.drawing.load(file); return !!file; };
      root.addEventListener('dragover', (e) => { if (e.dataTransfer!.types.includes('Files')) e.preventDefault(); });
      root.addEventListener('drop', (e) => { if (e.dataTransfer!.types.includes('Files')) e.preventDefault(), this.give(e.dataTransfer!.files); });

      w.setInterval(() => { fleet.watch(); log.watch(); show.update(); tiles.draw(); list.draw(); control.draw(); }, 200);
      this.draw = () => { field.ghost = hand.ghost() ?? show.timeline.ghost(); field.draw(); map.draw(); show.timeline.draw(); };
      if (this.shown) this.watch(true);
    }

    private watch(on: boolean) {
      this.keys!.listen(on);
      w.cancelAnimationFrame(this.frame);
      if (on) {
        w.addEventListener('paste', this.onPaste);
        w.addEventListener('blur', this.letGo);
        this.turn();
      } else {
        w.removeEventListener('paste', this.onPaste);
        w.removeEventListener('blur', this.letGo);
        this.letGo();
      }
    }
    private readonly turn = () => { this.frame = w.requestAnimationFrame(this.turn); this.draw(); };
    private readonly onPaste = (e: ClipboardEvent) => { if (this.give(e.clipboardData?.files || [])) e.preventDefault(); };
  }
  return tagName;
};
