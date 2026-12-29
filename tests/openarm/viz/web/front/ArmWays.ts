// Where this page sends the arms (ArmMover.ts), for every tab that draws them: a see-through arm runs ahead along the way and waits at its end. Red: there is no way to that pose
import type { Point } from 'srf-viz/pose';
import type { Scene3d } from 'srf-viz/scene3d';
import type { ArmMover, Plan } from './ArmMover.ts';

type Links = NonNullable<ReturnType<SrfViz.Host['urdfTransforms']>>;
type WaysHost = { latest(name: 'joint_states'): SrfViz.Messages[7] | undefined } & SrfViz.Host;

export const GHOST = [106, 169, 255], NO_WAY = [255, 107, 107];
const AHEAD = 3;  // times as fast as the arm
const POINTS = 40;  // enough for a smooth line

/** the joints of a plan at a time, straight between its points as the controller goes */
export function poseAt({ times, points, seconds }: Plan, time: number) {
  if (time >= seconds) return points.at(-1)!;
  const i = Math.max(1, times.findIndex((at) => at > time)), k = Math.max(0, (time - times[i - 1]) / (times[i] - times[i - 1]));
  return points[i].map((value, j) => points[i - 1][j] + (value - points[i - 1][j]) * k);
}

export class ArmWays {
  private paths = new WeakMap<Plan, Point[]>();

  constructor(private scene: Scene3d, private host: WaysHost, public mover: ArmMover | null = null) {}

  draw(links: Links) {
    for (const { plan, gone } of this.mover?.running() ?? []) {
      this.ghost(new Map(plan.joints.map((name, i) => [name, poseAt(plan, gone * AHEAD)[i]])), links, GHOST);
      this.scene.line(this.path(plan).map((point) => this.scene.project(point)), `rgb(${GHOST})`, 3);
    }
    for (const pose of this.mover?.unreachable() ?? []) this.ghost(pose, links, NO_WAY);
  }

  /** the links that would stand somewhere else with these joints */
  ghost(joints: ReadonlyMap<string, number>, links: Links, color: number[]) {
    const state = this.host.latest('joint_states');
    if (!state) return;
    const there = this.host.urdfTransforms(new Map([...state.names.map((name, i) => [name, state.positions[i]] as const), ...joints]))!;
    const moved = [...there].filter(([name, pose]) => pose.some((row, r) => row.some((value, c) => Math.abs(value - links.get(name)![r][c]) > 0.002)));
    this.scene.parts(this.host.urdfVisuals(new Map(moved)), { color, alpha: 0.4 });
  }

  /** the way of the hand */
  private path(plan: Plan) {
    let path = this.paths.get(plan);
    if (!path) {
      const every = Math.ceil(plan.points.length / POINTS), tip = plan.joints[0].replace(/joint\d+$/, 'hand_tcp');
      path = plan.points.filter((_, i) => i % every === 0 || i === plan.points.length - 1).map((q) => {
        const hand = this.host.urdfTransforms(new Map(plan.joints.map((name, i) => [name, q[i]])))!.get(tip)!;
        return [hand[0][3], hand[1][3], hand[2][3]];
      });
      this.paths.set(plan, path);
    }
    return path;
  }
}
