// The trajectory to where a handle was let go: planned, played in the view, and sent to the arm by the bar below (PlanBar.ts)
import { t } from 'srf-viz/i18n';
import { place, type Point } from 'srf-viz/pose';
import type { Scene3d } from 'srf-viz/scene3d';
import type { ArmHandle } from './ArmHandle.ts';
import type { ArmMover, Plan } from './ArmMover.ts';
import { poseAt } from './ArmWays.ts';
import { PLANNERS, type PlanBar, type PlanShown, type Way } from './PlanBar.ts';

/** path: the way of the TCP. sent: to the arm, the answer is on its way */
interface Planned { arm: ArmHandle; phase: PlanShown['phase']; text: SrfViz.Said; plan: Plan | null; path: Point[]; time: number; playing: boolean; sent: boolean }

const WAY = 'openarm.way';

export class PlanPlayer {
  private planned: Planned | null = null;
  private way: Way;
  private steppedAt = 0;

  /** letGo: the person gave the plan up, the handles go back to the arms */
  constructor(private host: SrfViz.Host, private mover: ArmMover, private bar: PlanBar, letGo: () => void) {
    const kept = host.router.getSearchParams().get(WAY);
    this.way = bar.way = kept === 'joint' ? kept : 'straight';
    bar.onWay = (way) => this.choose(way);
    bar.onPlay = () => this.play();
    bar.onSeek = (time) => { if (this.planned?.phase === 'ready') this.planned.time = time, this.planned.playing = false; };
    bar.onCancel = () => { if (this.planned?.sent || this.planned?.phase === 'going') void mover.halt(); this.planned = null; letGo(); };
    bar.onExecute = () => void this.execute();
  }

  /** what is on its way stays: its stop button must not go away */
  forget() { if (this.planned?.phase !== 'going') this.planned = null; }

  /** plans the way to where the handle is, and plays it once when it comes */
  async ask(arm: ArmHandle) {
    const mine: Planned = this.planned = { arm, phase: 'planning', text: t('openarm.planning'), plan: null, path: [], time: 0, playing: true, sent: false };
    try {
      const plan = await this.mover.plan(new Map(arm.joints.map(({ name }, i) => [name, arm.goal!.q[i]])), PLANNERS[this.way]);
      if (this.planned !== mine) return;
      const every = Math.ceil(plan.points.length / 40);  // enough for a smooth line
      const shown = plan.points.filter((_, i) => i % every === 0 || i === plan.points.length - 1);
      mine.path = shown.map((q) => place(this.host.urdfTransforms(new Map(plan.joints.map((name, i) => [name, q[i]])))!.get(arm.tip)!));
      Object.assign(mine, { plan, phase: 'ready', text: plan.straight ? t('openarm.planned_straight') : this.way === 'straight' ? t('openarm.planned_instead') : t('openarm.planned_joint') });
    } catch (error) {
      if (this.planned === mine) Object.assign(mine, { phase: 'failed', text: t('openarm.no_plan', (error as Error).message) });
    }
  }

  /** the joints of this arm as the plan plays now, null = none is played */
  playing(arm: ArmHandle): number[] | null {
    const { planned } = this;
    if (planned?.arm !== arm || planned.phase !== 'ready' || !planned.plan) return null;
    const pose = poseAt(planned.plan, planned.time);
    return arm.joints.map(({ name }) => pose[planned.plan!.joints.indexOf(name)]);
  }

  /** time goes on, and the bar shows it */
  step(now: number) {
    const passed = (now - this.steppedAt) / 1000, { planned } = this;
    this.steppedAt = now;
    if (!planned) return this.bar.show(null);
    const { plan, arm } = planned, seconds = plan?.seconds ?? 0;
    if (plan && planned.phase === 'going') {
      const gone = this.mover.going(plan);
      if (gone === undefined) return this.planned = null, this.bar.show(null);
      planned.time = Math.min(seconds, gone);
    } else if (plan && planned.playing) {
      planned.time = Math.min(seconds, planned.time + passed);
      planned.playing = planned.time < seconds;
    }
    this.bar.show({ side: arm.side, phase: planned.phase, text: planned.text, time: planned.time, seconds, playing: planned.playing });
  }

  /** the way of the hand */
  draw(scene: Scene3d) {
    if (!this.planned?.path.length || this.planned.phase === 'going') return;
    const { context } = scene, path = this.planned.path.map((point) => scene.project(point));
    scene.line(path, '#ffdc5a', 3);
    context.fillStyle = '#ffdc5a';
    for (const at of path) if (at) context.beginPath(), context.arc(at.x, at.y, 2.5, 0, 2 * Math.PI), context.fill();
  }

  private choose(way: Way) {
    this.way = way;
    this.host.router.replaceUpsertSearchParam({ [WAY]: way === 'straight' ? [] : [way] });
    if (this.planned && this.planned.phase !== 'going') void this.ask(this.planned.arm);
  }

  private play() {
    const { planned } = this;
    if (!planned?.plan) return;
    if (!planned.playing && planned.time >= planned.plan.seconds) planned.time = 0;
    planned.playing = !planned.playing;
  }

  private async execute() {
    const mine = this.planned;
    if (!mine?.plan || mine.phase !== 'ready' || mine.sent) return;
    mine.playing = false, mine.sent = true;
    const problem = await this.mover.execute(mine.plan);
    if (this.planned !== mine) return void (problem || this.mover.halt());  // canceled while the answer was on its way
    mine.sent = false;
    if (problem) mine.text = problem;
    else mine.phase = 'going', mine.text = t('openarm.going'), mine.arm.letGo();
  }
}
