// "Move the arms" of this page. The rules are in the viewer, the same as in Qt and in the terminal (viz/core/arm_mover.hpp): here are only the asking and what came back.
// While it is busy the viewer hears a tick every 0.1 s. When the page hangs or dies the ticks stop, and so do the arms. The panel (Arms.ts) and the tabs share one mover
import { t, tr } from 'srf-viz/i18n';

/** a trajectory of one arm: where its joints are at each of the times */
export interface Plan { plan: number; controller: string; joints: string[]; seconds: number; straight: boolean; times: number[]; points: number[][] }

type Pose = Record<string, number>;
interface Answer { ask: number; error: string; plan?: number }
/** viz/web/arm_teleop_rpc.hpp */
export interface Moving {
  driving: boolean;
  /** goes on only while it is asked again and again */
  busy: boolean;
  note: string;
  goals: Pose;
  runs: Record<string, { plan: number; gone: number }>;
  plans: Plan[];
  answers: Answer[];
  unreachable: Pose[];
}
export type Ask = (what: string, params: Record<string, unknown>) => Promise<Moving>;

const TICK_MS = 100;
const NO_WAY_MS = 6000;  // so long a pose that cannot be reached is shown

export class ArmMover {
  /** the page moves the arms, or not any more */
  onDriving = (_on: boolean) => {};
  /** what went wrong, '' = nothing any more */
  onTell = (_text: SrfViz.Said) => {};
  driving = false;
  private busy = false;
  private note = '';
  private goals = new Map<string, number>();  // joint → where it is on its way to
  private slid: Pose = {};  // sliders that the viewer has not heard of yet
  private plans = new Map<number, Plan>();
  private runs = new Map<string, { plan: Plan; since: number }>();  // controller → the trajectory it is on
  private refused: { poses: readonly ReadonlyMap<string, number>[]; until: number } = { poses: [], until: 0 };
  private waiting = new Map<number, (answer: Answer) => void>();
  private asked = 0;
  private calls = 0;   // sent so far
  private open = 0;    // not answered yet
  private halted = 0;  // what was sent up to here does not know yet that the arms were stopped
  private readonly page = Math.random().toString(36).slice(2) + Date.now().toString(36);

  constructor(private ask: Ask) { setInterval(() => this.tick(), TICK_MS); }

  start() { return this.call('start'); }

  halt() {
    this.forget();
    return this.call('stop', {}, (why) => t('openarm.not_stopped', why));
  }

  /** every joint of both arms to 0: they hang down */
  home() { return this.call('home'); }

  /** torque of one joint, or without a joint of all of them. Off: they fall */
  torque(ask: { on: boolean; joint?: string }) { return this.call('torque', ask, (why) => t('openarm.torque_failed', why)); }

  /** another App: nothing is known of its arms yet */
  clear() {
    if (this.busy) void this.halt(); else this.forget();
    this.giveUp(tr('openarm.lost'));
  }

  slide(joint: string, to: number) {
    if (!this.driving) return;
    this.slid[joint] = to;
    this.goals.set(joint, to);
  }

  /** where this joint is on its way to, undefined = it stands */
  goal(joint: string) { return this.goals.get(joint); }

  /** a trajectory from where the arm is, by srf-manipulation. Throws the reason when there is none */
  async plan(goals: ReadonlyMap<string, number>, planner: string) {
    const { error, plan } = await this.answer('plan', { goal: Object.fromEntries(goals), planner });
    if (error) throw new Error(error);
    return this.plans.get(plan!)!;
  }

  /** sends that trajectory. What went wrong, '' = the arm goes */
  async execute({ plan }: Plan) { return (await this.answer('execute', { plan })).error; }

  /** how long this plan is on its way, s. undefined = it ended */
  going(plan: Plan) {
    const run = this.runs.get(plan.controller);
    return run?.plan === plan ? (performance.now() - run.since) / 1000 : undefined;
  }

  /** the plans on their way, and for how long, s */
  running() { return [...this.runs.values()].map(({ plan, since }) => ({ plan, gone: (performance.now() - since) / 1000 })); }

  /** the poses that home() asked for a moment ago and no way leads to */
  unreachable() { return performance.now() < this.refused.until ? this.refused.poses : []; }

  private tick() {
    if (this.open) return;
    if (Object.keys(this.slid).length) void this.call('slide', { goals: this.slid });
    else if (this.busy) void this.call('tick');
  }

  private answer(what: string, params: Record<string, unknown>) {
    const ask = ++this.asked;
    return new Promise<Answer>((done) => {
      this.waiting.set(ask, done);
      void this.call(what, { ask, ...params });
    });
  }

  private async call(what: string, params: Record<string, unknown> = {}, failed = (why: string) => t('openarm.refused', why)) {
    const call = ++this.calls;
    if (what === 'slide') this.slid = {};
    this.open++;
    try {
      this.show(await this.ask(what, { page: this.page, ...params }), call);
    } catch (error) {  // the viewer hears no more ticks: the arms stop by themselves
      this.forget();
      this.note = String(error);
      this.onTell(failed(this.note));
      this.giveUp(this.note);
    } finally {
      this.open--;
    }
  }

  private show(now: Moving, call: number) {
    for (const plan of now.plans) this.plans.set(plan.plan, plan);
    if (call > this.halted) {
      this.drive(now.driving, now.busy);
      this.goals = new Map(Object.entries({ ...now.goals, ...this.slid }));
      for (const controller of this.runs.keys()) if (!now.runs[controller]) this.runs.delete(controller);
      for (const [controller, { plan, gone }] of Object.entries(now.runs)) {
        const own = this.plans.get(plan);
        if (own && this.runs.get(controller)?.plan !== own) this.runs.set(controller, { plan: own, since: performance.now() - gone * 1000 });
      }
      if (now.unreachable.length) this.refused = { poses: now.unreachable.map((pose) => new Map(Object.entries(pose))), until: performance.now() + NO_WAY_MS };
      if (now.note !== this.note) this.onTell(this.note = now.note);
    }
    for (const answer of now.answers) this.waiting.get(answer.ask)?.(answer), this.waiting.delete(answer.ask);
  }

  private drive(on: boolean, busy: boolean) {
    this.busy = busy;
    if (on !== this.driving) this.onDriving(this.driving = on);
  }

  /** no answer comes any more */
  private giveUp(error: string) {
    for (const [ask, done] of this.waiting) done({ ask, error });
    this.waiting.clear();
  }

  /** from here on this page moves nothing */
  private forget() {
    this.halted = this.calls;
    this.drive(false, false);
    this.goals.clear();
    this.slid = {};
    this.runs.clear();
  }
}
