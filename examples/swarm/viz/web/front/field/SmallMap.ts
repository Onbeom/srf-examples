import type { Fleet } from '../fleet/Fleet.ts';
import { leaderColor } from '../fleet/leader_color.ts';
import type { Orders } from '../orders/Orders.ts';
import { FENCE, type Field } from './Field.ts';

const SIDE = 296, SCALE = 7;  // 화소, 화소 / m
const onMap = (x: number, y: number): [number, number] => [SIDE / 2 + x * SCALE, SIDE / 2 - y * SCALE];

/** 구석의 작은 지도: 누르면 그리로 보고, 오른쪽 단추는 그리로 보낸다 */
export class SmallMap {
  constructor(private readonly canvas: HTMLCanvasElement, private readonly field: Field, private readonly fleet: Fleet, orders: Orders) {
    const { cam } = field;
    canvas.addEventListener('pointerdown', (e) => { const p = this.at(e); if (e.button === 2) orders.moveTo(...p); else canvas.setPointerCapture(e.pointerId), [cam.x, cam.y] = p; });
    canvas.addEventListener('pointermove', (e) => { if (e.buttons & 1) [cam.x, cam.y] = this.at(e); });
    canvas.addEventListener('contextmenu', (e) => e.preventDefault());
  }
  private at(e: PointerEvent): [number, number] { const r = this.canvas.getBoundingClientRect(); return [((e.clientX - r.left) / r.width * SIDE - SIDE / 2) / SCALE, (SIDE / 2 - (e.clientY - r.top) / r.height * SIDE) / SCALE]; }
  draw() {
    const { field, fleet } = this, m = this.canvas.getContext('2d')!;
    m.clearRect(0, 0, SIDE, SIDE); m.strokeStyle = '#3a4d72'; m.lineWidth = 2; m.strokeRect(...onMap(-FENCE, FENCE), FENCE * 2 * SCALE, FENCE * 2 * SCALE);
    for (const [name, d] of fleet.drones) { const [x, y] = onMap(d.p[0], d.p[1]); m.fillStyle = fleet.selected.has(name) ? '#60ff96' : leaderColor(d.leader); m.fillRect(x - 3, y - 3, 6, 6); }
    m.strokeStyle = '#dce7f7'; m.beginPath();
    for (const [x, y] of [[0, .45], [1, .45], [1, 1], [0, 1]]) { const p = field.plane(x * field.wide, y * field.high); if (p) m.lineTo(...onMap(...(p.map((v) => Math.max(-FENCE - 9, Math.min(FENCE + 9, v))) as [number, number]))); }
    m.closePath(); m.stroke();
  }
}
