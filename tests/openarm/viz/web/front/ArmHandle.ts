// The handle at the TCP of one arm, like the interactive marker of RViz: a ball to drag it anywhere, arrows along the axes of the robot, rings about its own. It knows the joints that bring the hand there
import { tr } from 'srf-viz/i18n';
import type { ArmMover } from './ArmMover.ts';
import type { ArmScene, Projected } from './ArmScene.ts';
import { solve, type Forward, type Limit, type Matrix } from './ik.ts';
import { add, column, dot, moved, place, turned } from './pose.ts';

export type Part = { kind: 'free' } | { kind: 'along' | 'around'; axis: number };
export type HandleHost = { latest(name: 'joint_states'): SrfViz.Messages[7] | undefined } & SrfViz.Host;
interface Joint { name: string; child: string; axis: number[]; limit: Limit }

const COLORS = ['#ff6b6b', '#54d18c', '#6aa9ff'];
const ARROW_M = 0.14, RING_M = 0.09;
const HIT_PX = 12, BALL_PX = 13;

function toSegment(x: number, y: number, a: Projected, b: Projected) {
  const dx = b.x - a.x, dy = b.y - a.y, k = Math.max(0, Math.min(1, ((x - a.x) * dx + (y - a.y) * dy) / (dx * dx + dy * dy || 1)));
  return Math.hypot(x - a.x - k * dx, y - a.y - k * dy);
}

export class ArmHandle {
  private target: Matrix | null = null;  // where it is being dragged, null = nobody holds it
  /** the joints that bring the hand to where the handle was dragged. reached: false = it does not get there */
  goal: { q: number[]; reached: boolean } | null = null;

  /** the arms of the URDF: the seven turning joints of a side, and the link of its TCP */
  static of(urdf: string, host: HandleHost, scene: ArmScene, mover: ArmMover): ArmHandle[] {
    const joints = [...new DOMParser().parseFromString(urdf, 'text/xml').querySelectorAll('robot > joint')];
    return ['left', 'right'].flatMap((side) => {
      const tip = joints.map((joint) => joint.querySelector('child')!.getAttribute('link')!).find((link) => link.includes(side) && link.endsWith('_tcp'));
      const chain = joints.filter((joint) => joint.getAttribute('type') === 'revolute' && joint.getAttribute('name')!.includes(`_${side}_joint`)).map((joint) => ({
        name: joint.getAttribute('name')!, child: joint.querySelector('child')!.getAttribute('link')!,
        axis: (joint.querySelector('axis')?.getAttribute('xyz') ?? '1 0 0').trim().split(/\s+/).map(Number),
        limit: { lower: Number(joint.querySelector('limit')?.getAttribute('lower')), upper: Number(joint.querySelector('limit')?.getAttribute('upper')) },
      }));
      return tip && chain.length ? [new ArmHandle(side, tip, chain, host, scene, mover)] : [];
    });
  }

  private constructor(readonly side: string, readonly tip: string, readonly joints: Joint[], private host: HandleHost, private scene: ArmScene, private mover: ArmMover) {}

  get held() { return !!this.target; }
  letGo() { this.target = this.goal = null; }

  /** where the arm is on its way to: also what a slider or an earlier drop asked for. null = it stands */
  aim(): number[] | null {
    const q = this.joints.map(({ name }) => this.mover.goal(name));
    return q.every((value) => value !== undefined) ? q as number[] : null;
  }

  /** every joint as it is, those of this arm at q */
  posed(q: readonly number[]) { return new Map([...this.now(), ...this.joints.map(({ name }, i) => [name, q[i]] as const)]); }

  dragTo(part: Part, from: { x: number; y: number }, x: number, y: number) {
    const { scene } = this, pose = this.pose()!, at = scene.project(place(pose));
    if (!at) return;
    const dx = x - from.x, dy = y - from.y;
    if (part.kind === 'free') {
      const { right, up } = scene.axes(), size = scene.metresPerPixel(at.depth);
      this.target = moved(pose, add(right.map((value) => value * dx * size), up, -dy * size));
    } else if (part.kind === 'along') {
      const axis = [0, 1, 2].map((i) => (i === part.axis ? 1 : 0)), end = scene.project(add(place(pose), axis, 0.05));
      if (!end) return;
      const sx = (end.x - at.x) / 0.05, sy = (end.y - at.y) / 0.05, size = sx * sx + sy * sy;
      if (size * scene.metresPerPixel(at.depth) ** 2 < 0.02) return;  // the arrow points at the eye: the pointer says nothing about it
      this.target = moved(pose, axis.map((value) => value * (dx * sx + dy * sy) / size));
    } else {
      let angle = Math.atan2(y - at.y, x - at.x) - Math.atan2(from.y - at.y, from.x - at.x);
      angle = Math.atan2(Math.sin(angle), Math.cos(angle));
      this.target = turned(pose, part.axis, dot(column(pose, part.axis), scene.axes().away) > 0 ? angle : -angle);
    }
    this.solve();
  }

  /** how deep the ball under this point lies, null = the ball is not there */
  ballAt(x: number, y: number) {
    const pose = this.pose(), at = pose && this.scene.project(place(pose));
    return at && Math.hypot(x - at.x, y - at.y) <= BALL_PX ? at.depth : null;
  }

  /** the nearest arrow or ring to this point, and how far it is, px */
  nearest(x: number, y: number): { part: Part; far: number } | null {
    const pose = this.pose();
    if (!pose || !this.scene.project(place(pose))) return null;
    let best: { part: Part; far: number } | null = null, near = HIT_PX;
    const look = (part: Part, a: Projected | null, b: Projected | null) => {
      const far = a && b ? toSegment(x, y, a, b) : Infinity;
      if (far < near) near = far, best = { part, far };
    };
    for (const axis of [0, 1, 2]) {
      const [a, b] = this.arrow(pose, axis), points = this.ring(pose, axis);
      look({ kind: 'along', axis }, a, b);
      for (let i = 1; i < points.length; ++i) look({ kind: 'around', axis }, points[i - 1], points[i]);
    }
    return best;
  }

  /** lit: the part that is held, or under the pointer */
  draw(lit: Part | null) {
    const { scene } = this, { context } = scene, pose = this.pose(), at = pose && scene.project(place(pose));
    if (!pose || !at) return;
    const is = (kind: Part['kind'], axis = -1) => lit?.kind === kind && (lit.kind === 'free' || lit.axis === axis);
    for (const axis of [0, 1, 2]) {
      scene.line(this.ring(pose, axis), COLORS[axis], is('around', axis) ? 5 : 2);
      const [a, b] = this.arrow(pose, axis);
      if (!a || !b) continue;
      scene.line([a, b], COLORS[axis], is('along', axis) ? 6 : 3);
      const angle = Math.atan2(b.y - a.y, b.x - a.x);
      context.fillStyle = COLORS[axis];
      context.beginPath();
      for (const [forth, across] of [[9, 0], [-5, 7], [-5, -7]]) context.lineTo(b.x + forth * Math.cos(angle) - across * Math.sin(angle), b.y + forth * Math.sin(angle) + across * Math.cos(angle));
      context.fill();
    }
    context.beginPath();
    context.arc(at.x, at.y, is('free') ? BALL_PX : BALL_PX - 3, 0, 2 * Math.PI);
    context.fillStyle = this.goal && !this.goal.reached ? '#ff6b6b' : '#ffdc5a';
    context.fill();
    context.font = '600 12px system-ui';
    context.lineWidth = 3, context.strokeStyle = '#000b', context.fillStyle = '#ffe178';
    const label = tr(`openarm.${this.side}`);
    context.strokeText(label, at.x + 16, at.y - 14), context.fillText(label, at.x + 16, at.y - 14);
  }

  private now() {
    const state = this.host.latest('joint_states');
    return new Map((state?.names ?? []).map((name, i) => [name, state!.positions[i]]));
  }

  private pose(): Matrix | null {
    const aim = this.aim();
    return this.target ?? (aim ? this.host.urdfTransforms(this.posed(aim)) : this.host.urdfTransforms())?.get(this.tip) ?? null;
  }

  private solve() {
    const forward: Forward = (q) => {
      const links = this.host.urdfTransforms(this.posed(q))!;
      return { tip: links.get(this.tip)!, joints: this.joints.map(({ child, axis }) => {
        const link = links.get(child)!, length = Math.hypot(...axis);
        return { point: place(link), axis: [0, 1, 2].map((r) => dot(link[r], axis) / length) };
      }) };
    };
    const at = this.now(), start = this.goal?.reached ? this.goal.q : this.aim() ?? this.joints.map(({ name }) => at.get(name) ?? 0);
    this.goal = solve(forward, start, this.joints.map(({ limit }) => limit), this.target!);
  }

  private arrow(pose: Matrix, axis: number) { return [0, 1].map((k) => this.scene.project(add(place(pose), [0, 1, 2].map((i) => (i === axis ? 1 : 0)), k ? ARROW_M : 0.03))); }  // along the axes of the robot

  private ring(pose: Matrix, axis: number) {
    return Array.from({ length: 41 }, (_, i) => {
      const angle = i / 40 * 2 * Math.PI, u = column(pose, (axis + 1) % 3), v = column(pose, (axis + 2) % 3);
      return this.scene.project(add(add(place(pose), u, RING_M * Math.cos(angle)), v, RING_M * Math.sin(angle)));
    });
  }
}
