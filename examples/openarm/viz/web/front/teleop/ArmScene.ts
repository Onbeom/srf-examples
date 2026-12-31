import { ArmWays, GHOST, NO_WAY, type OpenArmApi } from 'openarm-srf';
import { tr } from 'srf-viz/i18n';
import { Scene3d } from 'srf-viz/scene3d';
import type { PhoneArm } from './PhoneArm.ts';
import type { PhoneTeleopHost } from './PhoneTeleopHost.ts';

const WAY_POINTS = 24;
const GOAL_COLORS = { left: '#ffb347', right: '#4fc3f7' }, AXES = ['#ff6b6b', '#54d18c', '#6aa9ff'];

/** the arms in the middle of the tab: as they are, where the phones want them, and the ways that the OpenArm panel (openarm-srf) sends them */
export class ArmScene {
  private readonly scene = new Scene3d({ yaw: -1.57, pitch: 1.2, distance: 1.45, tx: 0, ty: 0, tz: 0.42 });  // from behind the arms: left is left
  private readonly ways: ArmWays;
  private frame = 0;

  constructor(private readonly host: PhoneTeleopHost, private readonly phones: readonly PhoneArm[]) {
    this.scene.lookOnly();
    this.ways = new ArmWays(this.scene, host);
  }

  get canvas() { return this.scene.canvas; }

  start() { this.frame = this.host.window.requestAnimationFrame(() => this.draw()); }
  stop() { this.host.window.cancelAnimationFrame(this.frame); }

  private draw() {
    this.start();
    const { host, scene, ways, phones } = this;
    if (!scene.begin()) return;
    scene.parts(host.urdfVisuals());
    const links = host.urdfTransforms();
    ways.mover = (host.plugin('openarm')?.api as OpenArmApi | undefined)?.mover ?? null;
    if (!links) return;
    ways.draw(links);
    for (const phone of phones) if (phone.joints) this.drawWay(phone, phone.joints, links);
    for (const phone of phones) {
      const { pose } = phone, hand = links.get(`openarm_${phone.side}_hand_tcp`);
      if (hand && pose) this.drawGoal(phone, pose, [hand[0][3], hand[1][3], hand[2][3]]);
    }
  }

  /** the point the phone wants, its axes, and how far the hand is from it */
  private drawGoal({ side, unreachable }: PhoneArm, { position: p, orientation: q }: SrfViz.Messages[12]['pose'], hand: number[]) {
    const { scene } = this, { context } = scene, no = !!unreachable, color = no ? `rgb(${NO_WAY})` : GOAL_COLORS[side], point = [p.x, p.y, p.z], goal = scene.project(point);
    if (!goal) return;
    const axes = [
      [1 - 2 * (q.y * q.y + q.z * q.z), 2 * (q.x * q.y + q.w * q.z), 2 * (q.x * q.z - q.w * q.y)],
      [2 * (q.x * q.y - q.w * q.z), 1 - 2 * (q.x * q.x + q.z * q.z), 2 * (q.y * q.z + q.w * q.x)],
      [2 * (q.x * q.z + q.w * q.y), 2 * (q.y * q.z - q.w * q.x), 1 - 2 * (q.x * q.x + q.y * q.y)],
    ];
    context.setLineDash([5, 4]);
    scene.line([scene.project(hand), goal], color, 2);
    context.setLineDash([]);
    axes.forEach((axis, i) => scene.line([goal, scene.project(axis.map((value, k) => point[k] + 0.09 * value))], AXES[i], 3));
    context.fillStyle = color;
    context.beginPath();
    context.arc(goal.x, goal.y, 8, 0, 2 * Math.PI);
    context.fill();
    context.font = '600 13px system-ui, sans-serif';
    context.fillText(tr(no ? 'teleop.goal_no_way' : 'teleop.goal', tr(`openarm-srf.arms.${side}`), Math.round(100 * Math.hypot(...point.map((value, i) => value - hand[i])))), goal.x + 14, goal.y - 12);
  }

  /** the arm where it is going, see-through, and the way of its hand: every joint goes as fast as the others and stands when it is there, as the node moves them */
  private drawWay({ side, unreachable }: PhoneArm, target: Map<string, number>, links: NonNullable<ReturnType<PhoneTeleopHost['urdfTransforms']>>) {
    const { host, scene, ways } = this, state = host.latest('joint_states');
    if (!state) return;
    const now = new Map(state.names.map((name, i) => [name, state.positions[i]])), most = Math.max(...[...target].map(([name, to]) => Math.abs(to - (now.get(name) ?? to))));
    if (most < 0.03) return;
    const at = (part: number) => host.urdfTransforms(new Map([...now, ...[...target].map(([name, to]) => { const from = now.get(name) ?? to; return [name, from + Math.max(-most * part, Math.min(most * part, to - from))] as const; })]))!;
    const color = unreachable ? NO_WAY : GHOST;
    ways.ghost(target, links, color);
    scene.line(Array.from({ length: WAY_POINTS + 1 }, (_, i) => { const hand = at(i / WAY_POINTS).get(`openarm_${side}_hand_tcp`)!; return scene.project([hand[0][3], hand[1][3], hand[2][3]]); }), `rgb(${color})`, 3);
  }
}
