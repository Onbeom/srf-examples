// <recycling-ws-mission-map>: the "mission markers" tab. The map (MarkerCanvas.ts) with a sidebar: bins, places, cells and gates, the search route, and the driving test
//   경로는 따로 없다: 셀 순서 (셀 properties.order) 대로 셀 가운데를 지나면 벽·게이트 때문에 Nav2 는 게이트로만 간다
import { elementDefine, eventClickDelegateLight, onConnectedAfter, onConnectedBody, query } from '@dooboostore/simple-web-component';
import { say, t } from 'srf-viz/i18n';
import { button, elementOf, setLevel } from 'srf-viz/util';
import { Lines } from '../Lines.ts';
import type { CellRoutes } from './CellRoutes.ts';
import type { Layers } from './Layers.ts';
import type { MarkerBook } from './MarkerBook.ts';
import { MarkerCanvas, type Scene } from './MarkerCanvas.ts';
import { AREAS, BINS, SPOTS, TARGET, areaOf, searchNo, searchPoints, towards, yawOf, zoneName, type Marker, type Picking, type Point, type Spot, type Zone } from './markers.ts';
import type { MissionHost } from './MissionHost.ts';

export interface MissionMap extends HTMLElement {
  book: MarkerBook;
  routes: CellRoutes;
  layers: Layers;
  /** the map under the markers */
  grid: () => ReturnType<Scene['grid']>;
  robot: MissionHost['robotPose'];
  /** what the next presses on the map give */
  readonly picking: Picking | null;
  tell(text: SrfViz.Said, level?: string): void;
  /** the lists and the map say what the book has now */
  showBook(): void;
  /** this layer was switched */
  showLayer(layer: string, on: boolean): void;
  draw(): void;
}

const SEARCH = '#c38bff', BIN = 'rgba(92, 200, 120, 0.95)';
// 지도 위 색이 무엇인지 — 누르면 그 층을 켜고 끈다 (브라우저에 기억). '' = 끌 수 없다
const LEGEND: [layer: string, color: string, label: SrfViz.Said, look: 'box' | 'line' | 'dash' | 'arrow'][] = [
  ['cell', AREAS.cell.stroke, t('recycling-ws.mission.cell'), 'box'], ['gate', AREAS.gate.stroke, t('recycling-ws.mission.gate'), 'line'], ['bin', BIN, t('recycling-ws.mission.bin'), 'box'],
  ['approach', '#ff8c42', t('recycling-ws.mission.in_front_of_a_bin'), 'arrow'], ['start', '#5cc8ff', t('recycling-ws.mission.robot_start'), 'arrow'], ['search', SEARCH, t('recycling-ws.mission.search_point_2'), 'arrow'],
  ['search_path', 'rgba(80, 220, 140, 0.95)', t('recycling-ws.mission.expected_search_route_around_the_search_points'), 'line'], ['search_wp', '#ff7ab6', t('recycling-ws.mission.search_waypoints_search_points_and_both_ends_of_the_gates'), 'arrow'],
  ['goal_path', 'rgba(34, 211, 238, 0.95)', t('recycling-ws.mission.expected_path_to_a_goal_start_end'), 'line'], ['goal_wp', '#a5f3fc', t('recycling-ws.mission.goal_waypoints_both_ends_of_the_gates'), 'arrow'],
  ['blocked', '#ff4d4d', t('recycling-ws.mission.blocked_part'), 'dash'], ['plan', '#ff3d00', t('recycling-ws.mission.last_nav2_path'), 'line'], ['', '#ffb02e', t('recycling-ws.mission.being_set'), 'dash'],
];
const TITLES = {
  'draw-cell': 'box_click_two_corners', 'draw-gate': 'line_click_a_point_in_one_cell_a_point_in_the_next_cell_the', 'add-search': 'click_the_spot_click_the_side_to_face_keep_setting_more_canc', 'show-route': 'search_points_in_order_cell_gate_waypoints_and_the_bt_naviga', 'drive-route': 'search_points_in_order_from_the_robot_s_current_spot_detecti',
  'set-goal': 'click_the_spot_to_go_to_on_the_map_click_the_side_to_face_na', 'drive-cells': 'to_the_goal_the_middles_of_the_gates_and_the_goal_with_navig', 'preview-goal': 'click_the_start_spot_the_side_to_face_the_end_spot_the_side', clear: 'clear_the_goal_path_cell_path_and_nav2_path_drawings_orange',
};
const at = ({ x, y }: Point) => `(${x.toFixed(2)}, ${y.toFixed(2)})`;
const sizeOf = ({ size }: Zone) => `${size.x.toFixed(2)}×${size.y.toFixed(2)} m`;
const degrees = ({ pose }: Marker) => ((yawOf(pose.orientation) * 180) / Math.PI).toFixed(0);

export default (w: SrfViz.Host['window']) => {
  const tagName = 'recycling-ws-mission-map';
  if (w.customElements.get(tagName)) return tagName;
  const element = elementOf(w.document);

  @elementDefine(tagName, { window: w })
  class MissionMapImpl extends w.HTMLElement implements MissionMap, Scene {
    book!: MarkerBook;
    routes!: CellRoutes;
    layers!: Layers;
    grid!: MissionMap['grid'];
    robot!: MissionMap['robot'];
    private map: MarkerCanvas | null = null;
    @query('canvas') private canvas!: HTMLCanvasElement;
    @query('.legend') private legend!: HTMLElement;
    @query('.places') private placeBox!: HTMLElement;
    @query('.area-title') private areaTitle!: HTMLElement;
    @query('.areas') private areaBox!: HTMLElement;
    private readonly rows = new Map<string, Record<'name' | 'where' | 'line2', HTMLElement>>();
    private readonly lines = new Lines(this);
    picking: Picking | null = null;
    hover: Point | null = null;
    private drag: (Point & { moved: boolean }) | null = null;
    private moved = false;      // 사용자가 끌거나 확대했으면 크기가 바뀌어도 맞추지 않는다

    @onConnectedBody
    render() {
      const tool = (name: string, key: string, look = '') => `<button type="button" class="${name} ${look}">${t(`recycling-ws.${key.includes('.') ? key : `mission.${key}`}`)}</button>`;
      const head = (key: string, name = '') => `<div class="muted head ${name}">${t(`recycling-ws.mission.${key}`)}</div>`;
      return `
        <style>
          recycling-ws-mission-map { display: flex; width: 100%; height: 100%; overflow: hidden; }
          recycling-ws-mission-map > .map { position: relative; flex: 1; min-width: 0; }
          recycling-ws-mission-map canvas { position: absolute; inset: 0; width: 100%; height: 100%; display: block; cursor: grab; touch-action: none; }
          recycling-ws-mission-map canvas.picking { cursor: crosshair; }
          recycling-ws-mission-map > .side { width: 440px; flex: none; display: flex; flex-direction: column; border-left: 1px solid #253042; background: #10151d; font-size: 12px; }
          recycling-ws-mission-map .tools { padding: 10px 12px; border-bottom: 1px solid #253042; }
          recycling-ws-mission-map .list { flex: 1; min-height: 0; overflow-y: auto; padding: 0 12px 12px; }
          recycling-ws-mission-map button { white-space: nowrap; }
          recycling-ws-mission-map .head { font-size: 11px; letter-spacing: 0.04em; text-transform: uppercase; margin: 12px 0 6px; }
          recycling-ws-mission-map .group { display: flex; flex-wrap: wrap; gap: 6px; }
          recycling-ws-mission-map .draw-cell { border-left: 4px solid ${AREAS.cell.stroke}; }
          recycling-ws-mission-map .draw-gate { border-left: 4px solid ${AREAS.gate.stroke}; }
          recycling-ws-mission-map .add-search { border-left: 4px solid ${SEARCH}; }
          recycling-ws-mission-map .status { margin-top: 10px; line-height: 1.4; }
          recycling-ws-mission-map .legend { display: flex; flex-wrap: wrap; gap: 4px 12px; margin-top: 8px; font-size: 11px; }
          recycling-ws-mission-map .legend > span { display: inline-flex; align-items: center; gap: 5px; white-space: nowrap; }
          recycling-ws-mission-map .legend > .layer { cursor: pointer; user-select: none; }
          recycling-ws-mission-map .legend > .off { opacity: 0.35; text-decoration: line-through; }
          recycling-ws-mission-map .box { width: 12px; height: 9px; border: 2px solid var(--of); }
          recycling-ws-mission-map .dash { width: 16px; border-top: 2px dashed var(--of); }
          recycling-ws-mission-map .arrow { width: 9px; height: 9px; border-radius: 50%; background: var(--of); box-shadow: 7px 0 0 -3px var(--of); margin-right: 6px; }
          recycling-ws-mission-map .line { width: 16px; height: 3px; background: var(--of); }
          recycling-ws-mission-map .row { display: grid; grid-template-columns: 110px 1fr auto; column-gap: 8px; align-items: center; padding: 5px 0 5px 6px; border-bottom: 1px solid #1a2230; border-left: 4px solid var(--of); }
          recycling-ws-mission-map .areas > .row { grid-template-columns: 1fr auto; }
          recycling-ws-mission-map .row > .pick { width: 100%; text-align: left; overflow: hidden; text-overflow: ellipsis; }
          recycling-ws-mission-map .row > .remove { padding: 1px 8px; }
          recycling-ws-mission-map .row > div { min-width: 0; }
          recycling-ws-mission-map .line1 { display: flex; justify-content: space-between; gap: 8px; font-family: ui-monospace, monospace; }
          recycling-ws-mission-map .line1 > .name { white-space: nowrap; flex: none; }
          recycling-ws-mission-map .line1 > .where { white-space: nowrap; overflow: hidden; text-overflow: ellipsis; min-width: 0; }
          recycling-ws-mission-map .line2 { font-family: ui-monospace, monospace; font-size: 11px; opacity: 0.75; white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
        </style>
        <div class="map"><canvas></canvas></div>
        <div class="side">
          <div class="tools">
            <div class="group">${tool('save', 'save_to_the_map', 'primary')}${tool('fit', 'fit_the_map')}${tool('cancel', 'manipulator.cancel')}</div>
            ${head('cells_gates')}
            <div class="group">${tool('draw-cell', 'cell_2')}${tool('draw-gate', 'gate_2')}</div>
            ${head('search_route_the_places_it_visits_to_look_for_items')}
            <div class="group">${tool('add-search', 'search_point')}${tool('remove-last', 'remove_the_last')}${tool('remove-all', 'remove_all')}${tool('show-route', 'show_the_route')}${tool('drive-route', 'drive_the_route', 'primary')}</div>
            ${head('driving_test_nav2')}
            <div class="group">${tool('stop', 'manipulator.paused', 'danger')}${tool('set-goal', 'set_a_goal')}${tool('drive-cells', 'drive_the_cell_path', 'primary')}${tool('preview-goal', 'path_to_a_goal')}${tool('clear', 'manipulator.clear')}</div>
            <div class="muted status">${t('recycling-ws.mission.item_click_on_the_map_area_cell_gate_two_corners_spot_spot_s')}</div>
            <div class="legend"></div>
          </div>
          <div class="list">
            ${head('bins_places')}
            <div class="places"></div>
            ${head('cells_gates', 'area-title')}
            <div class="areas"></div>
          </div>
        </div>
      `;
    }

    private showPlaces() {
      for (const [name, key] of Object.entries(TITLES)) say(this.querySelector<HTMLElement>(`.${name}`)!, t(`recycling-ws.mission.${key}`), 'title');
      for (const bin of BINS) {
        const spot = SPOTS.find(({ key }) => key === `a${bin.tag}`)!;
        this.rows.set(String(bin.tag), this.row(this.placeBox, BIN, () => this.book.remove([zoneName(bin)], t((tr) => `${tr(bin.label)} ${tr('recycling-ws.mission.bin')}`)),
          { label: t((tr) => `${tr('recycling-ws.mission.bin')} · ${tr(bin.label)}`), title: t('recycling-ws.mission.press_then_click_two_corners_on_the_map'), pick: () => this.startPick({ bin }) }));
        this.placeRow(spot, t('recycling-ws.mission.nav2_destination_press_click_the_spot_on_the_map_click_the_s'));
      }
      this.placeRow(SPOTS.find(({ key }) => key === 'start')!, t('recycling-ws.mission.press_click_the_spot_on_the_map_click_the_side_to_face_this'));
    }

    @onConnectedAfter
    start() {
      const { canvas } = this, map = this.map = new MarkerCanvas(canvas, this);
      this.showPlaces();
      this.showLegend();
      canvas.addEventListener('pointerdown', (event) => {
        if (event.button !== 0) return;  // 왼쪽만
        canvas.setPointerCapture(event.pointerId);
        this.drag = { x: event.offsetX, y: event.offsetY, moved: false };
      });
      canvas.addEventListener('pointermove', (event) => this.onMove(event));
      canvas.addEventListener('pointerup', (event) => {
        const click = this.drag && !this.drag.moved;
        this.drag = null;
        if (click && this.picking) this.onPicked(this.picking, map.toWorld(event.offsetX, event.offsetY));
      });
      canvas.addEventListener('wheel', (event) => this.onWheel(event), { passive: false });
      new w.ResizeObserver(() => { if (!this.moved) map.cam.fitted = false; map.draw(); }).observe(canvas);  // 처음 보일 때 (크기가 정해질 때) 지도에 맞춘다
      this.showBook();
      this.lines.draw();
    }

    tell(text: SrfViz.Said, level = '') { this.lines.tell('status', text, level); }

    draw() { this.map?.draw(); }

    // ---- 지도: 끌기 = 이동 · 휠 = 확대 · 클릭 = 찍기 ----
    private onMove({ offsetX, offsetY }: PointerEvent) {
      const { drag } = this, map = this.map!;
      this.hover = map.toWorld(offsetX, offsetY);
      if (drag) {
        const dx = offsetX - drag.x, dy = offsetY - drag.y;
        if (Math.abs(dx) + Math.abs(dy) > 3) drag.moved = true;
        if (drag.moved) {
          this.moved = true;
          map.cam.x -= dx / map.cam.scale;
          map.cam.y += dy / map.cam.scale;
          drag.x = offsetX;
          drag.y = offsetY;
        }
      }
      map.draw();
    }

    private onWheel(event: WheelEvent) {
      event.preventDefault();
      this.moved = true;
      const map = this.map!, { cam } = map, before = map.toWorld(event.offsetX, event.offsetY);
      cam.scale = Math.min(2000, Math.max(5, cam.scale * Math.exp(-event.deltaY * 0.0015)));
      const after = map.toWorld(event.offsetX, event.offsetY);
      cam.x += before.x - after.x;
      cam.y += before.y - after.y;
      this.draw();
    }

    private startPick(what: Omit<Picking, 'first'>) {
      this.picking = { ...what, first: null };
      this.canvas.classList.add('picking');
      this.tell(what.search ? t((tr) => `${tr('recycling-ws.mission.search_point_2')} ${searchPoints(this.book.markers).length + 1}${tr('recycling-ws.mission.click_the_spot')}`) : what.preview ? t('recycling-ws.mission.planned_goal_path_click_the_start_spot')
        : what.area ? (what.area === AREAS.gate ? t('recycling-ws.mission.gate_click_the_first_point_in_one_cell') : t((tr) => `${tr(what.area!.label)}: ${tr('recycling-ws.mission.click_the_first_corner_on_the_map')}`))
          : what.bin ? t((tr) => `${tr(what.bin!.label)} ${tr('recycling-ws.mission.bin_click_the_first_corner_on_the_map')}`) : t((tr) => `${tr((what.spot ?? TARGET).label)}: ${tr('recycling-ws.mission.click_the_spot_on_the_map')}`), 'warn');
      this.draw();
    }

    private stopPick(message?: SrfViz.Said) {
      this.picking = null;
      this.canvas.classList.remove('picking');
      if (message) this.tell(message);
      this.draw();
    }

    private onPicked(picking: Picking, world: Point) {
      const { first } = picking;
      if (!first) {
        picking.first = world;
        this.tell(picking.preview ? t((tr) => `${tr('recycling-ws.mission.path_to_a_goal')}: ${picking.start ? tr('recycling-ws.mission.done') : tr('recycling-ws.mission.start')} — ${tr('recycling-ws.mission.click_the_side_to_face')}`) : picking.search ? t('recycling-ws.mission.search_point_click_the_side_to_face')
          : picking.area ? (picking.area === AREAS.gate ? t('recycling-ws.mission.gate_click_the_end_point_in_the_next_cell') : t((tr) => `${tr(picking.area!.label)}: ${tr('recycling-ws.mission.click_the_opposite_corner')}`))
            : picking.bin ? t((tr) => `${tr(picking.bin!.label)} ${tr('recycling-ws.mission.bin_click_the_opposite_corner')}`) : t((tr) => `${tr((picking.spot ?? TARGET).label)}: ${tr('recycling-ws.mission.click_the_side_to_face')}`), 'warn');
        this.draw();
        return;
      }
      const place = { x: first.x, y: first.y, yaw: towards(first, world) };
      if (picking.preview && !picking.start) {  // 시작 자리 → 시작 방향 → 끝 자리 → 끝 방향
        picking.start = place;
        picking.first = null;
        this.tell(t('recycling-ws.mission.planned_goal_path_click_the_end_spot'), 'warn');
      } else if (picking.search) {  // 저장하고 다음 점을 이어 찍는다
        this.book.saveSearch(place);
        picking.first = null;
        this.tell(t('recycling-ws.mission.search_point_click_the_next_spot_press_cancel_to_finish'), 'warn');
      } else {
        if (picking.preview) this.routes.previewCells(picking.start!, place);
        else if (picking.area) this.book.saveArea(picking.area, first, world);
        else if (picking.bin) this.book.saveBin(picking.bin, first, world);
        else if (picking.spot) this.book.saveSpot(picking.spot, place);
        else this.routes.planCells(place);
        this.stopPick();
      }
      this.draw();
    }

    // ---- 위쪽 단추 ----
    @eventClickDelegateLight('.save')
    onSave() { this.book.save(); }

    @eventClickDelegateLight('.fit')
    onFit() { this.map!.fit(); this.draw(); }

    @eventClickDelegateLight('.cancel')
    onCancel() { this.stopPick(t('recycling-ws.manipulator.cancel')); }

    @eventClickDelegateLight('.draw-cell')
    onDrawCell() { this.startPick({ area: AREAS.cell }); }

    @eventClickDelegateLight('.draw-gate')
    onDrawGate() { this.startPick({ area: AREAS.gate }); }

    @eventClickDelegateLight('.add-search')
    onAddSearch() { this.startPick({ search: true }); }

    @eventClickDelegateLight('.remove-last')
    onRemoveLast() {
      const last = searchPoints(this.book.markers).at(-1);
      if (last) this.book.remove([last.name], last.name);
    }

    @eventClickDelegateLight('.remove-all')
    onRemoveAll() {
      const names = searchPoints(this.book.markers).map(({ name }) => name);
      if (names.length) this.book.remove(names, t('recycling-ws.mission.search_route'));
    }

    @eventClickDelegateLight('.show-route')
    onShowRoute() { this.routes.showRoute(); }

    @eventClickDelegateLight('.drive-route')
    onDriveRoute() { this.routes.driveRoute(); }

    @eventClickDelegateLight('.stop')
    onStop() { this.routes.stop(); }

    @eventClickDelegateLight('.set-goal')
    onSetGoal() { this.startPick({ target: true }); }

    @eventClickDelegateLight('.drive-cells')
    onDriveCells() { this.routes.drive(); }

    @eventClickDelegateLight('.preview-goal')
    onPreviewGoal() { this.startPick({ preview: true }); }

    @eventClickDelegateLight('.clear')
    onClear() { this.routes.clear(); }

    // ---- 범례 ----
    showLayer(layer: string, on: boolean) { this.querySelector(`.legend > [data-layer=${layer}]`)?.classList.toggle('off', !on); }

    private showLegend() {
      const { layers } = this;
      this.legend.append(...LEGEND.map(([layer, color, label, look]) => {
        const item = element('span', 'muted'), sample = element('span', look);
        sample.style.setProperty('--of', color);
        item.append(sample, element('span', '', label));
        if (!layer) return item;
        item.classList.add('layer');
        item.classList.toggle('off', !layers.on(layer));
        item.dataset.layer = layer;
        item.addEventListener('click', () => { layers.turn(layer, !layers.on(layer)); this.draw(); });
        return say(item, t('recycling-ws.mission.press_to_turn_on_off_on_the_map'), 'title');
      }));
    }

    private removeSpot(spot: Spot) {
      const marker = spot.find(this.book.markers);
      if (marker) this.book.remove([marker.name], marker.name);
      else this.tell(t((tr) => `${tr(spot.label)}: ${tr('recycling-ws.mission.none_2')}`), 'warn');
    }

    // ---- 목록: [항목 단추] 이름 (저장되는 name) · 자리 / 둘째 줄 kind·tag·category — [×] ----
    private row(parent: HTMLElement, color: string, onRemove: () => void, item?: { label: SrfViz.Said; title: SrfViz.Said; pick(): void }) {
      const row = element('div', 'row'), text = element('div'), line1 = element('div', 'line1');
      const name = element('span', 'muted name', '-'), where = element('span', 'muted where'), line2 = element('div', 'muted line2');
      row.style.setProperty('--of', color);
      if (item) say(button(row, item.label, item.pick, 'pick'), item.title, 'title');
      line1.append(name, where);
      text.append(line1, line2);
      row.append(text);
      say(button(row, '×', onRemove, 'remove danger'), t('recycling-ws.manipulator.clear'), 'title');
      parent.append(row);
      return { name, where, line2 };
    }

    private placeRow(spot: Spot, title: SrfViz.Said) {
      this.rows.set(spot.key, this.row(this.placeBox, spot.color, () => this.removeSpot(spot), { label: spot.label, title, pick: () => this.startPick({ spot }) }));
    }

    private fill(key: string, name: string, line2: string[], where: SrfViz.Said, set: boolean) {
      const row = this.rows.get(key)!, level = set ? 'ok' : 'warn';
      setLevel(row.name, name, level);
      setLevel(row.where, where, level);
      row.line2.textContent = line2.filter(Boolean).join(' · ');
    }

    showBook() {
      if (!this.map) return;  // the tab was not opened yet: start() shows it
      const { zones, markers } = this.book;
      const unset = t('recycling-ws.mission.not_set');
      for (const bin of BINS) {
        const zone = zones.find(({ name }) => name === zoneName(bin));
        if (zone) this.fill(String(bin.tag), zone.name, [`kind=${zone.kind}`, `tag=${zone.properties?.tag}`, `category=${zone.properties?.category}`], `${at(zone.pose.position)} ${sizeOf(zone)}`, true);
        else this.fill(String(bin.tag), zoneName(bin), ['kind=bin', `tag=${bin.tag}`, `category=${bin.category}`], unset, false);
      }
      for (const spot of SPOTS) {
        const marker = spot.find(markers), { role, tag, category } = marker?.properties ?? spot.properties;
        this.fill(spot.key, marker?.name ?? spot.name, [`kind=${marker?.kind ?? spot.kind}`, tag ? `role=${role} tag=${tag}` : `role=${role}`, category ? `category=${category}` : ''], marker ? `${at(marker.pose.position)} ${degrees(marker)}°` : unset, !!marker);
      }
      const areas = zones.filter(areaOf).sort((a, b) => a.kind.localeCompare(b.kind) || a.name.localeCompare(b.name, undefined, { numeric: true }));
      say(this.areaTitle, t((tr) => `${tr('recycling-ws.mission.cells_gates_2')}${areas.filter(({ kind }) => kind === 'cell').length} · ${areas.filter(({ kind }) => kind === 'gate').length})`));
      this.areaBox.replaceChildren();
      const line = (names: string, color: string, label: SrfViz.Said, where: string, kind: string) => {
        const row = this.row(this.areaBox, color, () => this.book.remove([names], names));
        setLevel(row.name, label, 'ok');
        setLevel(row.where, where, 'ok');
        row.line2.textContent = kind;
      };
      for (const zone of areas) line(zone.name, areaOf(zone)!.stroke, zone.name, `${at(zone.pose.position)} ${sizeOf(zone)}`, `kind=${zone.kind}`);
      if (!areas.length) this.areaBox.append(element('div', 'muted', t('recycling-ws.mission.none_cell_gate')));
      for (const marker of searchPoints(markers)) line(marker.name, SEARCH, t((tr) => `${tr('recycling-ws.mission.search')} ${searchNo(marker)}`), `${at(marker.pose.position)} · ${degrees(marker)}°`, `${marker.name} · kind=search`);
      this.draw();
    }
  }

  return tagName;
};
