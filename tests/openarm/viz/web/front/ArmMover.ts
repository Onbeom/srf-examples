// Moves the arms for this page: sliders in short steps, sent again and again (when the page dies, the arm stops within a step), and planned trajectories.
// One page at a time: start() takes the arms, the page that had them stops. The panel (Arms.ts) and the tabs share one mover
import { t } from 'srf-viz/i18n';
import { limitsOf, nearOf, type Limits } from './limits.ts';
import { PLANNERS } from './PlanBar.ts';

/** the way to the arms (viz/web/arm_teleop.hpp). controllers: name → its joints, none = the arms take no commands */
export interface Drive {
  start(): Promise<{ token: number; controllers: Record<string, string[]> }>;
  move(goal: { token: number; controller: string; positions: number[]; seconds: number }): Promise<{ taken?: boolean; error?: string }>;
  stop(): Promise<{ error?: string }>;
  /** without a joint: all of them. Off: they fall */
  torque(ask: { on: boolean; joint?: string }): Promise<{ error?: string }>;
  /** start and goal: joint → value. Nothing moves */
  plan(ask: { start: Record<string, number>; goal: Record<string, number>; planner: string }): Promise<Plan & { error?: string }>;
  execute(ask: { token: number; controller: string; plan: number }): Promise<{ taken?: boolean; error?: string }>;
  alive(ask: { token: number }): Promise<{ taken?: boolean; running?: Record<string, boolean>; errors?: Record<string, string> }>;
}
/** a trajectory of one arm: where its joints are at each of the times */
export interface Plan { plan: number; controller: string; joints: string[]; seconds: number; straight: boolean; times: number[]; points: number[][] }

export const SILENT_MS = 1000;  // without joint_states for so long the arms are away
const SEND_MS = 200, STEP_S = 0.5;  // a step is longer than the time to the next one, so the arm does not stop between them
const ALIVE_MS = 150;    // while a trajectory goes: without this word for 0.5 s the viewer stops the arm (viz/web/arm_teleop.hpp)
const NO_WAY_MS = 6000;  // so long a pose that cannot be reached is shown
const SETTLE_MS = 1500;  // the last step is the slider itself: after this the arm stands, a little under it by its weight
const speedOf = (linear?: boolean) => (linear ? 0.05 : 0.5);  // m/s, rad/s: half of what the arms allow (configs/arms.yaml)

export class ArmMover {
  /** the page moves the arms, or not any more */
  onDriving = (_on: boolean) => {};
  /** what went wrong, '' = nothing any more */
  onTell = (_text: SrfViz.Said) => {};
  private at = new Map<string, number>();  // joint → where it is
  private heard = 0;  // when the last joint_states came, 0 = never
  private limits = new Map<string, Limits>();
  private urdf = '';
  private token = 0;  // 0 = this page does not move the arms
  private controllers: Record<string, string[]> = {};
  private goals = new Map<string, number>();  // joint → where the slider wants it, for every joint of a controller that is on its way
  private sending = new Set<string>();  // controllers whose last step is not answered yet
  private last = new Map<string, number>();  // controller → when its last step, the slider itself, was first sent
  private runs = new Map<string, { plan: Plan; since: number }>();  // controller → the trajectory it is on
  private refused: { poses: readonly ReadonlyMap<string, number>[]; until: number } = { poses: [], until: 0 };
  private asking = false;

  constructor(private drive: Drive) {
    setInterval(() => this.send(), SEND_MS);
    setInterval(() => void this.alive(), ALIVE_MS);
  }

  get driving() { return !!this.token; }

  /** joint_states as it came, and the URDF */
  hear({ names, positions }: { names: readonly string[]; positions: readonly number[] }, urdf: string) {
    if (urdf !== this.urdf) this.urdf = urdf, this.limits = limitsOf(urdf);
    this.at = new Map(names.map((name, i) => [name, positions[i]]));
    this.heard = Date.now();
  }

  /** another App: nothing is known of its arms yet */
  clear() {
    if (this.token) void this.halt();
    [this.at, this.limits, this.urdf, this.heard] = [new Map(), new Map(), '', 0];
  }

  async start() {
    this.onTell('');
    try {
      const { token, controllers } = await this.drive.start();
      if (!Object.keys(controllers).length) return this.onTell(t('openarm.read_only'));
      this.controllers = controllers;
      this.take(token);
    } catch (error) {
      this.onTell(String(error));
    }
  }

  async halt() {
    this.take(0);
    this.onTell('');
    try {
      const { error } = await this.drive.stop();
      if (error) this.onTell(t('openarm.not_stopped', error));
    } catch (error) {
      this.onTell(t('openarm.not_stopped', String(error)));
    }
  }

  /** every joint of both arms to 0: they hang down. The grippers stay as they are, so nothing falls out of them */
  async home() {
    if (!this.token) await this.start();
    const token = this.token;
    if (!token) return;
    const troubles: string[] = [], poses: ReadonlyMap<string, number>[] = [];
    this.refused.until = 0;
    for (const joints of Object.values(this.controllers)) {
      const limits = joints.map((name) => this.limits.get(name));
      if (limits.some((limit) => !limit || limit.linear) || joints.every((name) => Math.abs(this.at.get(name)!) < nearOf(false))) continue;
      const pose = new Map(joints.map((name, i) => [name, Math.min(limits[i]!.upper, Math.max(limits[i]!.lower, 0))] as const));
      try {  // planned, not straight there: the way goes around the body
        const plan = await this.plan(pose, PLANNERS.joint);
        if (token !== this.token) return;  // stopped while it was planned
        const problem = await this.execute(plan);
        if (problem) return this.onTell(problem);
      } catch (error) {
        troubles.push(error instanceof Error ? error.message : String(error)), poses.push(pose);
      }
    }
    this.refused = { poses, until: performance.now() + NO_WAY_MS };
    if (troubles.length) this.onTell(t('openarm.refused', troubles.join(' · ')));
  }

  /** torque of one joint, or without a joint of all of them. Off: they fall */
  async torque(ask: Parameters<Drive['torque']>[0]) {
    if (!ask.on && this.token) await this.halt();  // no slider goes on against a joint that falls
    this.onTell('');
    try {
      const { error } = await this.drive.torque(ask);
      if (error) this.onTell(t('openarm.torque_failed', error));
    } catch (error) {
      this.onTell(t('openarm.torque_failed', String(error)));
    }
  }

  /** a slider. A whole controller goes: its other joints to where they were going, or stay */
  slide(moved: string, to: number) {
    if (!this.token) return;
    for (const [controller, joints] of Object.entries(this.controllers)) {
      if (!joints.includes(moved) || joints.some((name) => !this.at.has(name))) continue;
      this.runs.delete(controller);  // the first step takes the place of the trajectory
      this.last.delete(controller);
      for (const name of joints) this.goals.set(name, name === moved ? to : this.goals.get(name) ?? this.at.get(name)!);
    }
  }

  /** a slider asked for this joint and it is on its way */
  sliding(joint: string) { return this.goals.has(joint); }

  /** where this joint is on its way to, undefined = it stands */
  goal(joint: string) {
    for (const { plan } of this.runs.values()) if (plan.joints.includes(joint)) return plan.points.at(-1)![plan.joints.indexOf(joint)];
    return this.goals.get(joint);
  }

  /** a trajectory from where the arm is, by srf-manipulation. Throws the reason when there is none */
  async plan(goals: ReadonlyMap<string, number>, planner: string) {
    const start = Object.fromEntries([...goals.keys()].map((name) => [name, this.at.get(name)!]));
    const plan = await this.drive.plan({ start, goal: Object.fromEntries(goals), planner });
    if (plan.error) throw new Error(plan.error);
    return plan;
  }

  /** sends that trajectory. What went wrong, '' = the arm goes */
  async execute(plan: Plan): Promise<SrfViz.Said> {
    const token = this.token;
    if (!token) return t('openarm.move_is_off');
    try {
      const { taken, error } = await this.drive.execute({ token, controller: plan.controller, plan: plan.plan });
      if (token !== this.token) return t('openarm.taken');
      if (taken) return this.take(0), t('openarm.taken');
      if (error) return t('openarm.refused', error);
    } catch (error) {
      return t('openarm.refused', String(error));
    }
    for (const name of plan.joints) this.goals.delete(name);
    this.runs.set(plan.controller, { plan, since: performance.now() });
    this.onTell('');
    return '';
  }

  /** how long this plan is on its way, s. undefined = it ended */
  going(plan: Plan) {
    const run = this.runs.get(plan.controller);
    return run?.plan === plan ? (performance.now() - run.since) / 1000 : undefined;
  }

  /** the plans on their way, and for how long, s */
  running() { return [...this.runs.values()].map(({ plan, since }) => ({ plan, gone: (performance.now() - since) / 1000 })); }

  /** the poses that home() asked for a moment ago and no way leads to */
  unreachable() { return performance.now() < this.refused.until ? this.refused.poses : []; }

  private take(token: number) {
    this.token = token;
    this.goals.clear();
    this.last.clear();
    this.runs.clear();
    this.onDriving(!!token);
  }

  private async alive() {
    if (!this.token || !this.runs.size || this.asking) return;
    const token = this.token, asked = new Map(this.runs);
    this.asking = true;
    try {
      const { taken, running, errors } = await this.drive.alive({ token });
      if (token !== this.token) return;
      if (taken) return this.take(0), this.onTell(t('openarm.taken'));
      for (const [controller, run] of asked) {
        if (running?.[controller] || this.runs.get(controller) !== run) continue;
        this.runs.delete(controller);
        if (errors?.[controller]) this.onTell(t('openarm.refused', errors[controller]));
      }
    } catch (error) {
      if (token === this.token) this.take(0), this.onTell(t('openarm.refused', String(error)));
    } finally {
      this.asking = false;
    }
  }

  /** one step toward the goals for each controller that is not there yet. Its joints arrive together */
  private send() {
    if (!this.token) return;
    if (Date.now() - this.heard > SILENT_MS) {  // the arms went away: when they are back the arm must not go on by itself
      if (this.goals.size || this.runs.size) void this.halt(), this.onTell(t('openarm.lost'));
      return;
    }
    for (const [controller, joints] of Object.entries(this.controllers)) {
      if (!this.goals.has(joints[0]) || this.sending.has(controller)) continue;
      const steps = joints.map((name) => {
        const linear = this.limits.get(name)?.linear, now = this.at.get(name)!, left = this.goals.get(name)! - now;
        return { now, left, seconds: Math.abs(left) / speedOf(linear), there: Math.abs(left) < nearOf(linear) };
      });
      if (steps.every((step) => step.there) || performance.now() - (this.last.get(controller) ?? Infinity) > SETTLE_MS) {
        this.last.delete(controller);
        for (const name of joints) this.goals.delete(name);  // the sliders follow the arm again
        continue;
      }
      const token = this.token, whole = Math.max(...steps.map((step) => step.seconds)), part = Math.min(1, STEP_S / whole), seconds = Math.max(0.1, whole * part);
      if (part < 1) this.last.delete(controller);
      else if (!this.last.has(controller)) this.last.set(controller, performance.now());
      this.sending.add(controller);
      this.drive.move({ token, controller, positions: steps.map((step) => step.now + step.left * part), seconds })
        .then(({ taken, error }) => {
          if (token !== this.token) return;
          if (taken) this.take(0), this.onTell(t('openarm.taken'));
          else if (error) {  // the slider is over: under an E-STOP the arm must not go on by itself after the reset
            for (const name of joints) this.goals.delete(name);
            this.last.delete(controller);
            this.onTell(t('openarm.refused', error));
          } else this.onTell('');
        }, (error) => { if (token === this.token) this.take(0), this.onTell(t('openarm.refused', String(error))); })
        .finally(() => this.sending.delete(controller));
    }
  }
}
