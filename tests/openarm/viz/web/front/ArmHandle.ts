// One arm and the handle at its TCP (srf-viz/tip_handle): where it was dragged, the joints that bring the hand there, and how far its gripper is to open
import { tr } from 'srf-viz/i18n';
import { dot, place, type Matrix } from 'srf-viz/pose';
import type { Scene3d } from 'srf-viz/scene3d';
import { TipHandle, type Grip, type Part } from 'srf-viz/tip_handle';
import type { ArmMover } from './ArmMover.ts';
import { solve, type Forward, type Limit } from './ik.ts';

export type HandleHost = { latest(name: 'joint_states'): SrfViz.Messages[7] | undefined } & SrfViz.Host;
interface Joint { name: string; child: string; axis: number[]; limit: Limit }
const limitOf = (joint: Element): Limit => ({ lower: Number(joint.querySelector('limit')?.getAttribute('lower')), upper: Number(joint.querySelector('limit')?.getAttribute('upper')) });


export class ArmHandle {
  private target: Matrix | null = null;  // where it is being dragged, null = nobody holds it
  /** the joints that bring the hand to where the handle was dragged. reached: false = it does not get there */
  goal: { q: number[]; reached: boolean } | null = null;
  private opened: number | null = null;  // how far its fingers are being dragged apart, null = nobody holds them
  private handle: TipHandle;

  /** the arms of the URDF: the seven turning joints of a side, and the link of its TCP */
  static of(urdf: string, host: HandleHost, scene: Scene3d, mover: ArmMover): ArmHandle[] {
    const joints = [...new DOMParser().parseFromString(urdf, 'text/xml').querySelectorAll('robot > joint')];
    return ['left', 'right'].flatMap((side) => {
      const tip = joints.map((joint) => joint.querySelector('child')!.getAttribute('link')!).find((link) => link.includes(side) && link.endsWith('_tcp'));
      const chain = joints.filter((joint) => joint.getAttribute('type') === 'revolute' && joint.getAttribute('name')!.includes(`_${side}_joint`)).map((joint) => ({
        name: joint.getAttribute('name')!, child: joint.querySelector('child')!.getAttribute('link')!,
        axis: (joint.querySelector('axis')?.getAttribute('xyz') ?? '1 0 0').trim().split(/\s+/).map(Number),
        limit: limitOf(joint),
      }));
      const finger = joints.find((joint) => joint.getAttribute('type') === 'prismatic' && joint.getAttribute('name')!.includes(`_${side}_finger`) && !joint.querySelector('mimic'));
      return tip && chain.length ? [new ArmHandle(side, tip, chain, finger ? { name: finger.getAttribute('name')!, limit: limitOf(finger) } : null, host, scene, mover)] : [];
    });
  }

  private constructor(readonly side: string, readonly tip: string, readonly joints: Joint[], private finger: { name: string; limit: Limit } | null, private host: HandleHost, scene: Scene3d, private mover: ArmMover) {
    this.handle = new TipHandle(scene, { size: 0.14, turns: [0, 1, 2], ahead: 2, across: 1 });
  }

  get held() { return !!this.target; }
  letGo() { this.target = this.goal = this.opened = null; }

  /** where the arm is on its way to: also what a slider or an earlier drop asked for. null = it stands */
  aim(): number[] | null {
    const q = this.joints.map(({ name }) => this.mover.goal(name));
    return q.every((value) => value !== undefined) ? q as number[] : null;
  }

  /** every joint as it is, those of this arm at q */
  posed(q: readonly number[]) { return new Map([...this.now(), ...this.joints.map(({ name }, i) => [name, q[i]] as const)]); }

  dragTo(part: Part, from: { x: number; y: number }, x: number, y: number) {
    const pose = this.pose(), grip = this.grip();
    if (!pose) return;
    if (part.kind === 'finger') {
      if (grip) this.opened = this.handle.open(pose, grip, part.side, x - from.x, y - from.y);
      return;
    }
    this.target = this.handle.drag(pose, part, from, x, y);
    this.solve();
  }

  dropFingers() { this.opened = null; }

  /** its fingers were let go: they go there as with their slider. false: this page does not move the arms */
  openGripper(): boolean {
    const { opened, finger } = this;
    this.opened = null;
    if (opened === null || !finger) return true;
    this.mover.slide(finger.name, opened);
    return this.mover.driving;
  }

  ballAt(x: number, y: number, touch: boolean) {
    const pose = this.pose();
    return pose && this.handle.ballAt(pose, x, y, touch);
  }

  nearest(x: number, y: number, touch: boolean) {
    const pose = this.pose();
    return pose && this.handle.nearest(pose, this.grip(), x, y, touch);
  }

  /** lit: the part that is held, or under the pointer */
  draw(lit: Part | null) {
    const pose = this.pose();
    if (pose) this.handle.draw(pose, this.grip(), lit, tr(`openarm.${this.side}`), this.goal?.reached !== false);
  }

  private grip(): Grip | null {
    const { finger } = this;
    if (!finger) return null;
    const at = this.opened ?? this.mover.goal(finger.name) ?? this.now().get(finger.name), { lower: least, upper: most } = finger.limit, open = Math.max(least, at ?? 0);
    return at === undefined ? null : { open, least, most, label: tr('openarm.grip_mm', (open * 1000).toFixed(0)) };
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
}
