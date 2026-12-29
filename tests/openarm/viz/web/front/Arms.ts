// <openarm-arms>: both arms, joint by joint (Joint.ts), whether they still send, what is wrong, and the torque of all of them.
// With "Move the arms" on, a slider under each joint moves it (ArmMover.ts)
import { elementDefine, eventClickDelegateLight, onConnectedAfter, onConnectedBody, onDisconnected } from '@dooboostore/simple-web-component';
import { say, t } from 'srf-viz/i18n';
import { element, setLevel } from 'srf-viz/util';
import { SILENT_MS, type ArmMover } from './ArmMover.ts';
import defineJoint, { type Joint } from './Joint.ts';
import { limitsOf, nearOf, type Limits } from './limits.ts';

interface Row { name: string; index: number; limits?: Limits; view: Joint }

export interface Arms extends HTMLElement {
  /** set before the element is on the page */
  mover: ArmMover;
  /** joint_states as it came, and the URDF */
  show(state: { names: readonly string[]; positions: readonly number[]; efforts: readonly number[] }, urdf: string): void;
  /** what the arms say of themselves on `diagnostics` */
  status(status: SrfViz.Messages[10]['status'][number]): void;
  clear(): void;
}

const DRAW_MS = 100, STATUS_MS = 3500, CONFIRM_MS = 3000;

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
    mover!: ArmMover;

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
      this.mover.onTell = (text) => say(this.querySelector<HTMLElement>('.note')!, text);
      this.mover.onDriving = (on) => {
        this.classList.toggle('driving', on);
        this.querySelector('.move')!.setAttribute('aria-pressed', String(on));
      };
      this.draw();
    }

    @onDisconnected
    stop() {
      w.clearInterval(this.timer);
      if (this.mover.driving) void this.mover.halt();
    }

    @eventClickDelegateLight('.move')
    onMove() { return this.mover.driving ? this.mover.halt() : this.mover.start(); }

    @eventClickDelegateLight('.halt')
    onHalt() { return this.mover.halt(); }

    @eventClickDelegateLight('.home')
    onHome() { return this.mover.home(); }

    /** letting go asks once more: the arms fall */
    @eventClickDelegateLight('.all')
    async onTorque() {
      const on = this.said.get('state') === 'active';
      if (on && performance.now() > this.sure) {
        this.sure = performance.now() + CONFIRM_MS;
        return this.drawTorque();
      }
      this.sure = 0;
      await this.mover.torque({ on: !on });
    }

    private drawTorque() {
      const button = this.querySelector<HTMLButtonElement>('.all')!, state = this.said.get('state'), on = state === 'active', sure = performance.now() < this.sure;
      button.disabled = !state;
      button.classList.toggle('sure', sure);
      button.setAttribute('aria-checked', String(on));
      say(button, t(sure ? 'openarm.torque_all_sure' : !state ? 'openarm.torque_all_unknown' : on ? 'openarm.torque_all_on' : 'openarm.torque_all_off'));
    }

    show({ names, positions, efforts }: Parameters<Arms['show']>[0], urdf: string) {
      [this.names, this.positions, this.efforts, this.urdf, this.at] = [names, positions, efforts, urdf, Date.now()];
      this.mover.hear({ names, positions }, urdf);
    }

    status({ level, message, values }: Parameters<Arms['status']>[0]) {
      this.said = new Map(values.map(({ key, value }) => [key, value]));
      this.saidAt = performance.now();
      setLevel(this.querySelector<HTMLElement>('.trouble')!, level ? message : '', level > 1 ? 'bad' : 'warn');
    }

    clear() {
      this.mover.clear();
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
        const at = this.positions[index], to = this.mover.goal(name), torque = this.said.get(`${name}/torque`);
        view.show(at, this.efforts[index], this.mover.sliding(name) || (to !== undefined && Math.abs(to - at) >= nearOf(limits?.linear)) ? to : undefined);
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
        view.onMove = (to) => this.mover.slide(name, to);
        view.onTorque = (on) => void this.mover.torque({ on, joint: name });
        sides.get(side)!.append(view);
        this.rows.push({ name, index, limits, view });
      }
      arms.append(...sides.values());
    }
  }

  return tagName;
};
