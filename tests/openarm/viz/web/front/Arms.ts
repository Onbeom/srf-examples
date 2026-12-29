// <openarm-arms>: the joints of each arm, where they are between their limits, and whether the arms still send them.
// With "Move the arms" on, a slider under each joint moves it. The arm goes to the slider in short steps, sent again and again: when this page dies, it stops within a step
import { elementDefine, eventClickDelegateLight, onConnectedAfter, onConnectedBody, onDisconnected } from '@dooboostore/simple-web-component';
import { say, t } from 'srf-viz/i18n';
import { element } from 'srf-viz/util';

/** what robot_description says of a joint: rad, a finger m */
interface Limits { linear: boolean; lower: number; upper: number }
interface Row { name: string; index: number; limits?: Limits; meter: HTMLMeterElement; value: HTMLElement; slider: HTMLInputElement; goal: HTMLElement }

/** the way to the arms (viz/web/arm_teleop.hpp). controllers: name → its joints, none = the arms take no commands */
export interface Drive {
  start(): Promise<{ token: number; controllers: Record<string, string[]> }>;
  move(goal: { token: number; controller: string; positions: number[]; seconds: number }): Promise<{ taken?: boolean; error?: string }>;
  stop(): Promise<{ error?: string }>;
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
  show(names: readonly string[], positions: readonly number[], urdf: string): void;
  clear(): void;
  /** a trajectory from where the arm is, by srf-manipulation. Throws the reason when there is none */
  plan(goals: ReadonlyMap<string, number>, planner: string): Promise<Plan>;
  /** sends that trajectory. What went wrong, '' = the arm goes */
  execute(plan: Plan): Promise<SrfViz.Said>;
  /** how long this plan is on its way, s. undefined = it ended */
  going(plan: Plan): number | undefined;
  halt(): Promise<void>;
  /** where this joint is on its way to, undefined = it stands */
  goal(joint: string): number | undefined;
}

const SILENT_MS = 1000, DRAW_MS = 100;
const SEND_MS = 200, STEP_S = 0.5;  // a step is longer than the time to the next one, so the arm does not stop between them
const ALIVE_MS = 150;    // while a trajectory goes: without this word for 0.5 s the viewer stops the arm (viz/web/arm_teleop.hpp)
const SETTLE_MS = 1500;  // the last step is the slider itself: after this the arm stands, a little under it by its weight
const speedOf = (linear?: boolean) => (linear ? 0.05 : 0.5);  // m/s, rad/s: half of what the arms allow (configs/arms.yaml)
const nearOf = (linear?: boolean) => (linear ? 0.0005 : 0.005);

/** the joints that move by themselves: the second finger follows the first (mimic) */
function limitsOf(urdf: string) {
  const joints = new Map<string, Limits>();
  for (const joint of new DOMParser().parseFromString(urdf, 'text/xml').querySelectorAll('robot > joint')) {
    const limit = joint.querySelector('limit');
    if (!limit || joint.querySelector('mimic')) continue;
    joints.set(joint.getAttribute('name')!, { linear: joint.getAttribute('type') === 'prismatic', lower: Number(limit.getAttribute('lower')), upper: Number(limit.getAttribute('upper')) });
  }
  return joints;
}

const inUnit = (value: number, linear?: boolean) => (linear ? `${(value * 1000).toFixed(1)} mm` : `${(value * (180 / Math.PI)).toFixed(1)}°`);

export default (w: Window) => {
  const tagName = 'openarm-arms';
  if (w.customElements.get(tagName)) return tagName;

  @elementDefine(tagName, { window: w })
  class ArmsImpl extends w.HTMLElement implements Arms {
    private rows: Row[] = [];
    private drawn = '';  // the names and the URDF that the rows were made of
    private names: readonly string[] = [];
    private positions: readonly number[] = [];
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
    private word = 0;
    private asking = false;

    @onConnectedBody
    render() {
      return `
        <style>
          openarm-arms { display: block; }
          openarm-arms h4 { margin: 12px 0 4px; }
          openarm-arms .joint { display: grid; grid-template-columns: 7.5em 1fr 5.5em; gap: 8px; align-items: center; padding: 3px 0; }
          openarm-arms .joint > .value { text-align: right; font-variant-numeric: tabular-nums; }
          openarm-arms meter, openarm-arms input { width: 100%; margin: 0; }
          openarm-arms.driving .joint { grid-template-columns: 4em 1fr 4.5em 5em; }
          openarm-arms .goal { text-align: right; opacity: .7; font-variant-numeric: tabular-nums; }
          openarm-arms.driving meter, openarm-arms:not(.driving) .joint > :is(input, .goal) { display: none; }
          openarm-arms.driving .move { background: #1f6f4a; border-color: #54d18c; }
          openarm-arms .note:empty { display: none; }
          openarm-arms .note { color: #ff6b6b; margin: 6px 0; overflow-wrap: anywhere; }
          openarm-arms .old { opacity: .45; }
        </style>
        <div class="state"></div>
        <div class="btn-row">
          <button type="button" class="move" aria-pressed="false">${t('openarm.move')}</button>
          <button type="button" class="halt danger">${t('openarm.stop')}</button>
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
    async onMove() {
      if (this.token) return this.halt();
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

    show(names: readonly string[], positions: readonly number[], urdf: string) {
      [this.names, this.positions, this.urdf, this.at] = [names, positions, urdf, Date.now()];
    }

    clear() {
      if (this.token) void this.halt();
      [this.names, this.positions, this.urdf, this.at] = [[], [], '', 0];
    }

    private draw() {
      const state = this.querySelector<HTMLElement>('.state')!, arms = this.querySelector<HTMLElement>('.arms')!;
      const silent = Date.now() - this.at, old = silent > SILENT_MS;
      say(state, !this.at ? t('openarm.waiting') : old ? t('openarm.silent', Math.floor(silent / 1000)) : t('openarm.connected'));
      state.style.color = old ? '#ff6b6b' : '#54d18c';
      arms.classList.toggle('old', old);
      const made = JSON.stringify([this.names, this.urdf]);
      if (made !== this.drawn) {
        this.drawn = made;
        this.make(arms);
      }
      for (const { name, index, limits, meter, value, slider, goal } of this.rows) {
        const at = this.positions[index], to = this.goal(name);
        if (!this.goals.has(name)) slider.value = String(at);
        goal.textContent = to === undefined || Math.abs(to - at) < nearOf(limits?.linear) ? '' : `→ ${inUnit(to, limits?.linear)}`;
        meter.value = at;
        value.textContent = inUnit(at, limits?.linear);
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
        const row = element('div', 'joint'), label = element('span', '', limits?.linear ? t('openarm.gripper') : rest), value = element('span', 'value');
        const meter = document.createElement('meter');
        label.title = name;
        meter.setAttribute('aria-label', name);
        if (limits) {
          [meter.min, meter.max] = [limits.lower, limits.upper];
          meter.title = `${inUnit(limits.lower, limits.linear)} … ${inUnit(limits.upper, limits.linear)}`;
        } else {
          meter.hidden = true;
        }
        const slider = document.createElement('input'), goal = element('span', 'goal');
        slider.type = 'range';
        slider.setAttribute('aria-label', name);
        if (limits) [slider.min, slider.max, slider.step] = [String(limits.lower), String(limits.upper), limits.linear ? '0.0005' : '0.005'];
        slider.disabled = !limits;
        row.append(label, meter, slider, value, goal);
        sides.get(side)!.append(row);
        const made: Row = { name, index, limits, meter, value, slider, goal };
        slider.addEventListener('input', () => this.slide(name, Number(slider.value)));
        this.rows.push(made);
      }
      arms.append(...sides.values());
    }
  }

  return tagName;
};
