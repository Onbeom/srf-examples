import type { Fleet } from '../fleet/Fleet.ts';
import type { Orders } from '../orders/Orders.ts';
import { FENCE, type Field, type Ghost } from './Field.ts';

const LONG = 1;  // m: 이보다 길게 그은 줄은 늘어세우기, 짧으면 그 자리로

/** 마당 위의 손: 고르기 (왼쪽), 보내기와 늘어세우기 (오른쪽), 돌려 보기 (가운데), 두 손가락 */
export class FieldHand {
  private turn: number[] | null = null;
  private line: { a: number[]; b: number[] } | null = null;
  private tap = false;  // 이동 모드에서 한 손가락이 닿았다: 떼면 보낸다 (둘째 손가락이 닿으면 확대다)
  private pinch: { x: number; y: number; far: number } | null = null;
  private readonly fingers = new Map<number, number[]>();

  constructor(private readonly canvas: HTMLCanvasElement, private readonly field: Field, private readonly fleet: Fleet, private readonly orders: Orders) {
    const { cam } = field;
    for (const name of ['pointerup', 'pointercancel'] as const) canvas.addEventListener(name, (e) => { this.fingers.delete(e.pointerId); if (name === 'pointercancel') field.box = this.line = this.turn = null, this.tap = false; });
    canvas.addEventListener('pointerdown', (e) => {
      canvas.setPointerCapture(e.pointerId); (canvas.ownerDocument.activeElement as HTMLElement | null)?.blur?.();
      const [x, y] = this.here(e);
      if (e.pointerType === 'touch') { this.fingers.set(e.pointerId, [x, y]); if (this.fingers.size > 1) { field.box = null; this.tap = false; this.pinch = this.spread(); return; } }
      if (e.button === 1 || (e.button === 0 && e.altKey)) this.turn = [x, y];
      else if (e.button === 2) { const p = this.ground(x, y); if (p) this.line = { a: p, b: p }; }
      else if (orders.mode && e.pointerType === 'touch') this.tap = true;
      else if (e.button === 0 && orders.mode) { const p = this.ground(x, y); if (p) orders.moveTo(...p); }
      else if (e.button === 0) field.box = { x, y, x2: x, y2: y };
    });
    canvas.addEventListener('pointermove', (e) => {
      const [x, y] = this.here(e);
      if (this.fingers.has(e.pointerId)) this.fingers.set(e.pointerId, [x, y]);
      if (this.pinch && this.fingers.size > 1) { const now = this.spread(); cam.distance = Math.max(3, Math.min(60, cam.distance * this.pinch.far / now.far)); cam.yaw += (now.x - this.pinch.x) * .005; cam.pitch = Math.max(.02, Math.min(1.5, cam.pitch + (now.y - this.pinch.y) * .005)); this.pinch = now; return; }
      if (field.box) field.box.x2 = x, field.box.y2 = y;
      if (this.line) this.line.b = this.ground(x, y) || this.line.b;
      if (this.turn) cam.yaw += (x - this.turn[0]) * .005, cam.pitch = Math.max(.02, Math.min(1.5, cam.pitch + (y - this.turn[1]) * .005)), this.turn = [x, y];
      if (!field.box && !this.line && !this.turn) fleet.hover = field.nearest(x, y)?.name || '';
    });
    canvas.addEventListener('pointerup', (e) => {
      this.turn = null;
      if (this.line) { const { a, b } = this.line, names = fleet.chosen(); this.line = null; if (names.length && this.long({ a, b })) orders.send(names, [{ points: orders.rank(names, a, b) }], { speed: 2 }); else orders.mode = '', orders.moveTo(a[0], a[1]); }
      if (this.tap) { this.tap = false; const p = this.ground(...this.here(e)); if (p) orders.moveTo(...p); }
      if (!field.box) return;
      const { box } = field, [x1, x2] = [box.x, box.x2].sort((a, b) => a - b), [y1, y2] = [box.y, box.y2].sort((a, b) => a - b), one = field.nearest(x1, y1);
      const found = x2 - x1 > 5 || y2 - y1 > 5 ? field.spots().filter(({ p }) => p.x >= x1 && p.x <= x2 && p.y >= y1 && p.y <= y2) : one ? [one] : [];
      fleet.pick(found.map((o) => o.name), e.shiftKey); field.box = null;
    });
    canvas.addEventListener('pointerleave', () => { fleet.hover = ''; });
    canvas.addEventListener('dblclick', (e) => { const one = field.nearest(...this.here(e), 30); if (one) fleet.pickSquad(one.d.leader); });
    canvas.addEventListener('contextmenu', (e) => e.preventDefault());
    canvas.addEventListener('wheel', (e) => { e.preventDefault(); cam.distance = Math.max(3, Math.min(60, cam.distance * Math.exp(e.deltaY * .001))); }, { passive: false });
  }
  /** 긋던 줄과 닿은 손가락을 버린다: 손을 떼어도 아무것도 안 나간다 */
  letGo() { this.line = null; this.tap = false; }
  /** 긋는 줄 위에 설 자리 */
  ghost(): Ghost | null {
    const { line } = this, names = line && this.long(line) ? this.fleet.chosen() : [];
    return line && names.length ? { points: this.orders.rank(names, line.a, line.b) } : null;
  }

  private long({ a, b }: { a: number[]; b: number[] }) { return Math.hypot(b[0] - a[0], b[1] - a[1]) > LONG; }
  private here(e: MouseEvent): [number, number] { const r = this.canvas.getBoundingClientRect(); return [e.clientX - r.left, e.clientY - r.top]; }
  private ground(x: number, y: number) { return this.field.plane(x, y)?.map((v) => Math.max(-FENCE, Math.min(FENCE, v))) as [number, number] | undefined; }
  // 두 손가락: 벌리면 확대, 같이 끌면 돌리기
  private spread() { const [a, b] = [...this.fingers.values()]; return { x: (a[0] + b[0]) / 2, y: (a[1] + b[1]) / 2, far: Math.max(20, Math.hypot(a[0] - b[0], a[1] - b[1])) }; }
}
