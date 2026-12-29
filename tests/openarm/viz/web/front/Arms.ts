// <openarm-arms>: both arms, joint by joint (Joint.ts), whether they still send, what is wrong, and the torque of all of them.
// With "Move the arms" on, a slider under each joint moves it. The arm goes to the slider in short steps, sent again and again: when this page dies, it stops within a step
import { elementDefine, eventClickDelegateLight, onConnectedAfter, onConnectedBody, onDisconnected } from '@dooboostore/simple-web-component';
import { say, t } from 'srf-viz/i18n';
import { element, setLevel } from 'srf-viz/util';
import { PLANNERS } from './PlanBar.ts';
import defineJoint, { nearOf, type Joint, type Limits } from './Joint.ts';

interface Row { name: string; index: number; limits?: Limits; view: Joint }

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

export interface Arms extends HTMLElement {
  drive: Drive;
  /** joint_states as it came, and the URDF */
  show(state: { names: readonly string[]; positions: readonly number[]; efforts: readonly number[] }, urdf: string): void;
  /** what the arms say of themselves on `diagnostics` */
  status(status: SrfViz.Messages[10]['status'][number]): void;
  clear(): void;
  /** a trajectory from where the arm is, by srf-manipulation. Throws the reason when there is none */
  plan(goals: ReadonlyMap<string, number>, planner: string): Promise<Plan>;
  /** sends that trajectory. What went wrong, '' = the arm goes */
  execute(plan: Plan): Promise<SrfViz.Said>;
  /** how long this plan is on its way, s. undefined = it ended */
  going(plan: Plan): number | undefined;
  /** the plans on their way, and for how long, s */
  running(): { plan: Plan; gone: number }[];
  /** the poses that a button asked for a moment ago and no way leads to */
  unreachable(): readonly ReadonlyMap<string, number>[];
  halt(): Promise<void>;
  /** where this joint is on its way to, undefined = it stands */
  goal(joint: string): number | undefined;
}

const SILENT_MS = 1000, DRAW_MS = 100, STATUS_MS = 3500, CONFIRM_MS = 3000;
const SEND_MS = 200, STEP_S = 0.5;  // a step is longer than the time to the next one, so the arm does not stop between them
const ALIVE_MS = 150;    // while a trajectory goes: without this word for 0.5 s the viewer stops the arm (viz/web/arm_teleop.hpp)
const NO_WAY_MS = 6000;  // so long a pose that cannot be reached is shown
const SETTLE_MS = 1500;  // the last step is the slider itself: after this the arm stands, a little under it by its weight
const speedOf = (linear?: boolean) => (linear ? 0.05 : 0.5);  // m/s, rad/s: half of what the arms allow (configs/arms.yaml)

/** the joints that move by themselves: the second finger follows the first (mimic) */
function limitsOf(urdf: string) {
  const joints = new Map<string, Limits>();
  for (const joint of new DOMParser().parseFromString(urdf, 'text/xml').querySelectorAll('robot > joint')) {
    const limit = joint.querySelector('limit');
    if (!limit || joint.querySelector('mimic')) continue;
    joints.set(joint.getAttribute('name')!, { linear: joint.getAttribute('type') === 'prismatic', lower: Number(limit.getAttribute('lower')), upper: Number(limit.getAttribute('upper')), effort: Number(limit.getAttribute('effort')) });
  }
  return joints;
}

export default (w: Window) => {
  const tagName = 'openarm-arms';
  if (w.customElements.get(tagName)) return tagName;

  @elementDefine(tagName, { window: w })
  class ArmsImpl extends w.HTMLElement implements Arms {
    private rows: Row[] = [];
    private drawn = '';  // the names and the URDF that the rows were made of
    private names: readonly string[] = [];
    private positions: readonly number[] = [];
    private efforts: readonly number[] = [];
    private said = new Map<string, string>();  // the values of the last status
    private saidAt = -Infinity;
    private sure = 0;  // until then the next press of the torque switch lets the arms go
    private urdf = '';
    private at = 0;  // when the last joint_states came, 0 = never
    private timer = 0;
    drive!: Drive;
    private token = 0;  // 0 = this page does not move the arms
    private controllers: Record<string, string[]> = {};
    private goals = new Map<string, number>();  // joint → where the slider wants it, for every joint of a controller that is on its way
    private sending = new Set<string>();  // controllers whose last step is not answered yet
    private last = new Map<string, number>();  // controller → when its last step, the slider itself, was first sent
    private sender = 0;
    private runs = new Map<string, { plan: Plan; since: number }>();  // controller → the trajectory it is on
    private refused: { poses: readonly ReadonlyMap<string, number>[]; until: number } = { poses: [], until: 0 };
    private word = 0;
    private asking = false;

    @onConnectedBody
    render() {
      return `
        <style>
          openarm-arms { display: block; }
          openarm-arms h4 { margin: 12px 0 4px; }
          openarm-arms .btn-row + .btn-row { margin-top: 6px; }
          openarm-arms .all[aria-checked=true] { background: #1f6f4a; border-color: #54d18c; }
          openarm-arms .all.sure { background: #7a4a12; border-color: #ffb36b; }
          openarm-arms .trouble { overflow-wrap: anywhere; }
          openarm-arms .trouble:empty { display: none; }
          openarm-arms.driving .move { background: #1f6f4a; border-color: #54d18c; }
          openarm-arms .note:empty { display: none; }
          openarm-arms .note { color: #ff6b6b; margin: 6px 0; overflow-wrap: anywhere; }
          openarm-arms .old { opacity: .45; }
        </style>
        <div class="state"></div>
        <div class="trouble" role="status"></div>
        <div class="btn-row">
          <button type="button" class="move" aria-pressed="false">${t('openarm.move')}</button>
          <button type="button" class="halt danger">${t('openarm.stop')}</button>
        </div>
        <div class="btn-row">
          <button type="button" class="home">${t('openarm.home')}</button>
          <button type="button" class="all" role="switch"></button>
        </div>
        <div class="note" role="status"></div>
        <div class="arms"></div>
      `;
    }

    @onConnectedAfter
    start() {
      this.timer = w.setInterval(() => this.draw(), DRAW_MS);
      this.sender = w.setInterval(() => this.send(), SEND_MS);
      this.word = w.setInterval(() => void this.alive(), ALIVE_MS);
      this.draw();
    }

    @onDisconnected
    stop() {
      w.clearInterval(this.timer);
      w.clearInterval(this.sender);
      w.clearInterval(this.word);
      if (this.token) void this.halt();
    }

    @eventClickDelegateLight('.move')
    onMove() { return this.token ? this.halt() : this.begin(); }

    private async begin() {
      this.tell('');
      try {
        const { token, controllers } = await this.drive.start();
        if (!Object.keys(controllers).length) return this.tell(t('openarm.read_only'));
        this.controllers = controllers;
        this.driving(token);
      } catch (error) {
        this.tell(String(error));
      }
    }

    @eventClickDelegateLight('.halt')
    async halt() {
      this.driving(0);
      this.tell('');
      try {
        const { error } = await this.drive.stop();
        if (error) this.tell(t('openarm.not_stopped', error));
      } catch (error) {
        this.tell(t('openarm.not_stopped', String(error)));
      }
    }

    /** every joint of both arms to 0: they hang down. The grippers stay as they are, so nothing falls out of them */
    @eventClickDelegateLight('.home')
    async onHome() {
      if (!this.token) await this.begin();
      const token = this.token;
      if (!token) return;
      const troubles: string[] = [], poses: ReadonlyMap<string, number>[] = [];
      this.refused.until = 0;
      for (const joints of Object.values(this.controllers)) {
        const rows = joints.map((name) => this.rows.find((row) => row.name === name)!);
        if (rows.some(({ limits }) => !limits || limits.linear) || rows.every(({ index }) => Math.abs(this.positions[index]) < nearOf(false))) continue;
        const pose = new Map(rows.map(({ name, limits }) => [name, Math.min(limits!.upper, Math.max(limits!.lower, 0))] as const));
        try {  // planned, not straight there: the way goes around the body
          const plan = await this.plan(pose, PLANNERS.joint);
          if (token !== this.token) return;  // stopped while it was planned
          const problem = await this.execute(plan);
          if (problem) return this.tell(problem);
        } catch (error) {
          troubles.push(error instanceof Error ? error.message : String(error)), poses.push(pose);
        }
      }
      this.refused = { poses, until: performance.now() + NO_WAY_MS };
      if (troubles.length) this.tell(t('openarm.refused', troubles.join(' · ')));
    }

    running() { return [...this.runs.values()].map(({ plan, since }) => ({ plan, gone: (performance.now() - since) / 1000 })); }

    unreachable() { return performance.now() < this.refused.until ? this.refused.poses : []; }

    /** letting go asks once more: the arms fall */
    @eventClickDelegateLight('.all')
    async onTorque() {
      const on = this.said.get('state') === 'active';
      if (on && performance.now() > this.sure) {
        this.sure = performance.now() + CONFIRM_MS;
        return this.drawTorque();
      }
      this.sure = 0;
      await this.torque({ on: !on });
    }

    private async torque(ask: Parameters<Drive['torque']>[0]) {
      if (!ask.on && this.token) await this.halt();  // no slider goes on against a joint that falls
      this.tell('');
      try {
        const { error } = await this.drive.torque(ask);
        if (error) this.tell(t('openarm.torque_failed', error));
      } catch (error) {
        this.tell(t('openarm.torque_failed', String(error)));
      }
    }

    private drawTorque() {
      const button = this.querySelector<HTMLButtonElement>('.all')!, state = this.said.get('state'), on = state === 'active', sure = performance.now() < this.sure;
      button.disabled = !state;
      button.classList.toggle('sure', sure);
      button.setAttribute('aria-checked', String(on));
      say(button, t(sure ? 'openarm.torque_all_sure' : !state ? 'openarm.torque_all_unknown' : on ? 'openarm.torque_all_on' : 'openarm.torque_all_off'));
    }

    private driving(token: number) {
      this.token = token;
      this.goals.clear();
      this.last.clear();
      this.runs.clear();
      this.classList.toggle('driving', !!token);
      this.querySelector('.move')!.setAttribute('aria-pressed', String(!!token));
    }

    private tell(text: SrfViz.Said) { say(this.querySelector<HTMLElement>('.note')!, text); }

    /** a slider. A whole controller goes: its other joints to where they were going, or stay */
    private slide(moved: string, to: number) {
      if (!this.token) return;
      for (const [controller, joints] of Object.entries(this.controllers)) {
        if (!joints.includes(moved)) continue;
        this.runs.delete(controller);  // the first step takes the place of the trajectory
        this.last.delete(controller);
        for (const name of joints) this.goals.set(name, name === moved ? to : this.goals.get(name) ?? this.positions[this.names.indexOf(name)]);
      }
    }

    goal(joint: string) {
      for (const { plan } of this.runs.values()) if (plan.joints.includes(joint)) return plan.points.at(-1)![plan.joints.indexOf(joint)];
      return this.goals.get(joint);
    }

    async plan(goals: ReadonlyMap<string, number>, planner: string) {
      const start = Object.fromEntries([...goals.keys()].map((name) => [name, this.positions[this.names.indexOf(name)]]));
      const plan = await this.drive.plan({ start, goal: Object.fromEntries(goals), planner });
      if (plan.error) throw new Error(plan.error);
      return plan;
    }

    async execute(plan: Plan): Promise<SrfViz.Said> {
      const token = this.token;
      if (!token) return t('openarm.move_is_off');
      try {
        const { taken, error } = await this.drive.execute({ token, controller: plan.controller, plan: plan.plan });
        if (token !== this.token) return t('openarm.taken');
        if (taken) return this.driving(0), t('openarm.taken');
        if (error) return t('openarm.refused', error);
      } catch (error) {
        return t('openarm.refused', String(error));
      }
      for (const name of plan.joints) this.goals.delete(name);
      this.runs.set(plan.controller, { plan, since: performance.now() });
      this.tell('');
      return '';
    }

    going(plan: Plan) {
      const run = this.runs.get(plan.controller);
      return run?.plan === plan ? (performance.now() - run.since) / 1000 : undefined;
    }

    private async alive() {
      if (!this.token || !this.runs.size || this.asking) return;
      const token = this.token, asked = new Map(this.runs);
      this.asking = true;
      try {
        const { taken, running, errors } = await this.drive.alive({ token });
        if (token !== this.token) return;
        if (taken) return this.driving(0), this.tell(t('openarm.taken'));
        for (const [controller, run] of asked) {
          if (running?.[controller] || this.runs.get(controller) !== run) continue;
          this.runs.delete(controller);
          if (errors?.[controller]) this.tell(t('openarm.refused', errors[controller]));
        }
      } catch (error) {
        if (token === this.token) this.driving(0), this.tell(t('openarm.refused', String(error)));
      } finally {
        this.asking = false;
      }
    }

    /** one step toward the goals for each controller that is not there yet. Its joints arrive together */
    private send() {
      if (!this.token) return;
      if (Date.now() - this.at > SILENT_MS) {  // the arms went away: when they are back the arm must not go on by itself
        if (this.goals.size || this.runs.size) void this.halt(), this.tell(t('openarm.lost'));
        return;
      }
      const rows = new Map(this.rows.map((row) => [row.name, row]));
      for (const [controller, joints] of Object.entries(this.controllers)) {
        if (!this.goals.has(joints[0]) || this.sending.has(controller)) continue;
        const steps = joints.map((name) => {
          const row = rows.get(name)!, linear = row.limits?.linear, now = this.positions[row.index], left = this.goals.get(name)! - now;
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
            if (taken) this.driving(0), this.tell(t('openarm.taken'));
            else if (error) {  // the slider is over: under an E-STOP the arm must not go on by itself after the reset
              for (const name of joints) this.goals.delete(name);
              this.last.delete(controller);
              this.tell(t('openarm.refused', error));
            } else this.tell('');
          }, (error) => { if (token === this.token) this.driving(0), this.tell(t('openarm.refused', String(error))); })
          .finally(() => this.sending.delete(controller));
      }
    }

    show({ names, positions, efforts }: Parameters<Arms['show']>[0], urdf: string) {
      [this.names, this.positions, this.efforts, this.urdf, this.at] = [names, positions, efforts, urdf, Date.now()];
    }

    status({ level, message, values }: Parameters<Arms['status']>[0]) {
      this.said = new Map(values.map(({ key, value }) => [key, value]));
      this.saidAt = performance.now();
      setLevel(this.querySelector<HTMLElement>('.trouble')!, level ? message : '', level > 1 ? 'bad' : 'warn');
    }

    clear() {
      if (this.token) void this.halt();
      [this.names, this.positions, this.efforts, this.urdf, this.at] = [[], [], [], '', 0];
      this.forget();
    }

    private forget() {
      this.said.clear();
      this.querySelector('.trouble')!.textContent = '';
    }

    private draw() {
      if (this.said.size && performance.now() - this.saidAt > STATUS_MS) this.forget();
      const state = this.querySelector<HTMLElement>('.state')!, arms = this.querySelector<HTMLElement>('.arms')!;
      const silent = Date.now() - this.at, old = silent > SILENT_MS;
      say(state, !this.at ? t('openarm.waiting') : old ? t('openarm.silent', Math.floor(silent / 1000)) : t('openarm.connected'));
      state.style.color = old ? '#ff6b6b' : '#54d18c';
      arms.classList.toggle('old', old);
      const made = JSON.stringify([this.names, this.urdf]);
      if (made !== this.drawn) {
        this.drawn = made;
        this.make(arms);
        return;  // a new row has nothing to show in until it is on the page
      }
      this.drawTorque();
      for (const { name, index, limits, view } of this.rows) {
        const at = this.positions[index], to = this.goal(name), torque = this.said.get(`${name}/torque`);
        view.show(at, this.efforts[index], this.goals.has(name) || (to !== undefined && Math.abs(to - at) >= nearOf(limits?.linear)) ? to : undefined);
        view.state(torque === undefined ? null : torque === 'on', this.said.get(`${name}/error`) ?? '');
      }
    }

    private make(arms: HTMLElement) {
      const joints = limitsOf(this.urdf), sides = new Map<string, HTMLElement>();
      this.rows = [];
      arms.replaceChildren();
      const sorted = this.names.map((name, index) => ({ name, index, limits: joints.get(name) }))
        .sort((a, b) => Number(!!a.limits?.linear) - Number(!!b.limits?.linear) || a.name.localeCompare(b.name));  // the gripper stands last
      for (const { name, index, limits } of sorted) {
        const [, side, rest] = /(left|right)_(.+)$/.exec(name) ?? ['', 'other', name];
        if (joints.size && !limits) continue;
        if (!sides.has(side)) {
          const one = element('section');
          one.append(element('h4', '', t(`openarm.${side}`)));
          sides.set(side, one);
        }
        const view = w.document.createElement(defineJoint(w)) as Joint;
        view.joint = name;
        view.label = limits?.linear ? t('openarm.gripper') : rest;
        view.limits = limits;
        view.onMove = (to) => this.slide(name, to);
        view.onTorque = (on) => void this.torque({ on, joint: name });
        sides.get(side)!.append(view);
        this.rows.push({ name, index, limits, view });
      }
      arms.append(...sides.values());
    }
  }

  return tagName;
};
