// <multi-snake-formation-driving-map>: the main tab. The common map, the start area, the chargers and the robots with their numbers. Also where an initial pose or a place to go is picked
import { elementDefine, onConnectedAfter, onConnectedBody, query } from '@dooboostore/simple-web-component';
import { say, t } from 'srf-viz/i18n';
import type { Costmap, LabMap, Picking, Point, Scan, Status } from '../types.ts';
import { floorPicture } from './floor_picture.ts';
import { MapDrawing } from './MapDrawing.ts';
import { MapView } from './MapView.ts';
import { Trails } from './Trails.ts';

export interface FormationMap extends HTMLElement {
  setMap(map: LabMap): void;
  show(status: Status): void;
  /** what the robots see around them, under everything but the map */
  showSeen(costmaps: Costmap[], scans: Scan[]): void;
  /** what the next press on the map gives. A drag gives where the robot looks */
  pick(what: Picking): void;
  /** heading: only when it was dragged */
  picked(what: NonNullable<Picking>, at: Point, heading?: number): void;
}

export default (w: SrfViz.Host['window']) => {
  const tagName = 'multi-snake-formation-driving-map';
  if (w.customElements.get(tagName)) return tagName;

  @elementDefine(tagName, { window: w })
  class FormationMapImpl extends w.HTMLElement implements FormationMap {
    picked!: FormationMap['picked'];
    @query('canvas') private canvas!: HTMLCanvasElement | null;
    @query('.hint') private hint!: HTMLElement;
    private map: LabMap | null = null;
    private floor: HTMLCanvasElement | null = null;
    private status: Status | null = null;
    private costmaps: Costmap[] = [];
    private scans: Scan[] = [];
    private readonly trails = new Trails();
    private readonly view = new MapView(this);
    private readonly drawing = new MapDrawing(this.view, this.trails);
    private picking: Picking = null;
    private draft: { from: Point; to: Point } | null = null;
    private pointers = new Map<number, Point>();
    private asked = false;

    @onConnectedBody
    render() {
      return `
        <style>
          multi-snake-formation-driving-map { position: absolute; inset: 0; display: block; background: var(--bg); }
          multi-snake-formation-driving-map canvas { width: 100%; height: 100%; display: block; touch-action: none; }
          multi-snake-formation-driving-map canvas.picking { cursor: crosshair; }
          multi-snake-formation-driving-map .hint { position: absolute; left: 50%; top: 12px; transform: translateX(-50%); padding: 6px 12px; border-radius: 6px; background: var(--accent); color: #08130d; font-size: 13px; font-weight: 600; max-width: 90%; }
          multi-snake-formation-driving-map .hint:empty { display: none; }
        </style>
        <canvas></canvas><div class="hint"></div>
      `;
    }

    @onConnectedAfter
    start() {
      const canvas = this.canvas!;
      new w.ResizeObserver(() => { this.fit(); this.redraw(); }).observe(this);
      const at = (event: PointerEvent | WheelEvent) => { const box = canvas.getBoundingClientRect(); return { x: event.clientX - box.left, y: event.clientY - box.top }; };
      canvas.addEventListener('pointerdown', (event) => {
        canvas.setPointerCapture(event.pointerId);
        this.pointers.set(event.pointerId, at(event));
        if (this.pointers.size > 1) { this.draft = null; this.redraw(); }  // two fingers zoom, they pick nothing
        else if (this.picking && event.button === 0) { const from = this.view.toMap(at(event)); this.draft = { from, to: from }; this.redraw(); }
      });
      canvas.addEventListener('pointermove', (event) => {
        const before = this.pointers.get(event.pointerId);
        if (!before) return;
        const now = at(event);
        if (this.draft) { this.draft.to = this.view.toMap(now); this.redraw(); return; }
        const other = [...this.pointers].find(([id]) => id !== event.pointerId)?.[1];
        if (other) this.view.zoom(other, Math.hypot(now.x - other.x, now.y - other.y) / Math.max(1, Math.hypot(before.x - other.x, before.y - other.y)));
        else this.view.drag(now.x - before.x, now.y - before.y);
        this.pointers.set(event.pointerId, now);
        this.redraw();
      });
      const up = (event: PointerEvent) => {
        this.pointers.delete(event.pointerId);
        const { draft, picking } = this;
        this.draft = null;
        if (!draft || !picking || event.type === 'pointercancel') return;
        this.picked(picking, draft.from, this.heading(draft));
      };
      canvas.addEventListener('pointerup', up);
      canvas.addEventListener('pointercancel', up);
      canvas.addEventListener('lostpointercapture', (event) => { this.pointers.delete(event.pointerId); });  // a finger whose end was missed
      canvas.addEventListener('wheel', (event) => { event.preventDefault(); this.view.zoom(at(event), Math.exp(-event.deltaY / 500)); this.redraw(); }, { passive: false });
      this.drawHint();
    }

    setMap(map: LabMap) {
      this.map = map;
      this.floor = floorPicture(w.document, map);
      this.fit();
      this.redraw();
    }

    show(status: Status) {
      this.status = status;
      this.trails.follow(status.robots);
      this.redraw();
    }

    showSeen(costmaps: Costmap[], scans: Scan[]) {
      this.costmaps = costmaps;
      this.scans = scans;
      this.redraw();
    }

    pick(what: Picking) {
      this.picking = what;
      this.draft = null;
      this.drawHint();
      this.redraw();
    }

    private drawHint() {
      const { canvas, picking } = this;
      if (!canvas) return;  // the tab was not shown yet: start() draws it
      canvas.classList.toggle('picking', picking !== null);
      say(this.hint, picking ? t(`multi-snake-formation-driving.map.${picking.what === 'place' ? 'press_the_place' : 'press_and_drag'}`, picking.robot.name) : '');
    }

    /** none when the finger only trembled */
    private heading({ from, to }: { from: Point; to: Point }) {
      const dx = to.x - from.x, dy = to.y - from.y;
      return Math.hypot(dx, dy) * this.view.scale > 12 ? Math.atan2(dy, dx) : undefined;
    }

    private fit() { if (this.map && this.clientWidth) this.view.fit(this.map); }

    private redraw() {
      if (this.asked) return;
      this.asked = true;
      w.requestAnimationFrame(() => { this.asked = false; this.draw(); });
    }

    private draw() {
      const { canvas, map, floor, status, costmaps, scans, draft, picking } = this, ratio = w.devicePixelRatio || 1, width = this.clientWidth, height = this.clientHeight;
      if (!canvas || !width || !map || !floor) return;
      if (canvas.width !== Math.round(width * ratio) || canvas.height !== Math.round(height * ratio)) { canvas.width = Math.round(width * ratio); canvas.height = Math.round(height * ratio); }
      const c = canvas.getContext('2d')!;
      c.setTransform(ratio, 0, 0, ratio, 0, 0);
      c.clearRect(0, 0, width, height);
      this.drawing.draw(c, { map, floor, costmaps, scans, status, draft: draft && picking && { picking, from: draft.from, heading: this.heading(draft) } });
    }
  }

  return tagName;
};
