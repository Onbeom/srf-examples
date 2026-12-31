// <recycling-ws-moveit>: the target in numbers, the planner and the buttons of the MoveIt panel. The tab with the arm is in view/MoveItView.ts
import { elementDefine, eventChangeDelegateLight, eventClickDelegateLight, eventInputDelegateLight, onConnectedAfter, onConnectedBody, query } from '@dooboostore/simple-web-component';
import { say, t } from 'srf-viz/i18n';
import { elementOf, numberDialog } from 'srf-viz/util';
import { field } from '../field.ts';
import { Lines } from '../Lines.ts';
import type { Goals } from './Goals.ts';
import type { Field, Mode, Target } from './Target.ts';

const FIELDS: Record<Field, [label: string, step: number]> = { x: ['X', 0.0001], y: ['Y', 0.0001], z: ['Z', 0.0001], pitch: ['Pitch', 0.01], grip: ['Grip', 0.1], speed: ['Speed ×', 0.1] };
const MODES: Record<Mode, string> = { xy: 'XY', z: 'Z', pitch: 'Pitch', grip: 'Grip' };
const key = (name: string) => `recycling-ws.moveit.${name}`;
/** the slider over the planned path */
export interface Trajectory { points: number; index: number; locked: boolean }

export interface MoveIt extends HTMLElement {
  target: Target;
  goals: Goals;
  /** draw the reachable space */
  readonly workspace: boolean;
  tell(line: 'status' | 'state', text: SrfViz.Said, level?: string): void;
  showField(name: Field): void;
  /** this list of goals changed */
  showChoice(name: 'planner' | 'controller'): void;
  showTrajectory(trajectory: Trajectory): void;
}

export default (w: SrfViz.Host['window']) => {
  const tagName = 'recycling-ws-moveit';
  if (w.customElements.get(tagName)) return tagName;
  const element = elementOf(w.document);

  @elementDefine(tagName, { window: w })
  class MoveItImpl extends w.HTMLElement implements MoveIt {
    target!: Target;
    goals!: Goals;
    workspace = true;
    @query('.grip') private grip!: HTMLInputElement;
    @query('.moveit-grip-value') private gripValue!: HTMLElement;
    @query('.moveit-grip-visual') private gripVisual!: HTMLElement;
    @query('.scrub') private scrub!: HTMLInputElement | null;
    private readonly lines = new Lines(this);
    private trajectory: Trajectory | null = null;
    private ask!: ReturnType<typeof numberDialog>;

    @onConnectedBody
    render() {
      const choice = (label: string, inner: string) => `<div class="moveit-field"><label>${label}</label>${inner}</div>`;
      const { mode } = this.target;
      return `
        <style>recycling-ws-moveit { display: contents; }</style>
        ${field('status', 'status')}
        ${field('state', 'state')}
        <div class="moveit-grid">
          ${Object.entries(FIELDS).map(([name, [label]]) => choice(label, `<button type="button" class="value-button" data-field="${name}"></button>`)).join('')}
          ${choice('Planner', '<select class="value-button planner"></select>')}
          ${choice('Controller', '<select class="value-button controller"></select>')}
          <label class="moveit-check"><input type="checkbox" class="cartesian" checked>Cartesian</label>
          <label class="moveit-check"><input type="checkbox" class="workspace" checked>${t(key('reachable_space'))}</label>
        </div>
        <div class="field"><label>grip</label><input type="range" class="grip" min="0" max="27" step="0.1" value="0"><div class="moveit-grip-visual"><span class="jaw"></span><span class="jaw"></span></div><div class="moveit-grip-value"></div></div>
        <div class="btn-row">${Object.entries(MODES).map(([name, label]) => `<button type="button" data-mode="${name}" class="${name === mode ? 'primary' : ''}">${label}</button>`).join('')}</div>
        <div class="muted">${t(key('drag_mode_pick_an_item_then_drag_the_tcp_marker_pitch_down'))}</div>
        <div class="btn-row"><button type="button" data-pose="cruise">${t(key('drive_pose'))}</button><button type="button" class="primary" data-pose="stow">STOW</button></div>
        <div class="btn-row"><button type="button" class="current">Current</button><button type="button" class="plan">Plan</button><button type="button" class="execute primary">Execute</button><button type="button" class="cancel danger">Cancel</button></div>
        <div class="field"><label>trajectory</label><input type="range" class="scrub" min="0" max="0" value="0" disabled></div>
      `;
    }

    @onConnectedAfter
    start() {
      this.ask = numberDialog(this);
      for (const name of Object.keys(FIELDS) as Field[]) {
        say(this.querySelector<HTMLElement>(`[data-field=${name}]`)!, t(key('click_to_edit')), 'title');
        this.showField(name);
      }
      this.showChoice('planner');
      this.showChoice('controller');
      this.lines.draw();
      if (this.trajectory) this.showTrajectory(this.trajectory);
    }

    tell(line: 'status' | 'state', text: SrfViz.Said, level = '') { this.lines.tell(line, text, level); }

    showField(name: Field) {
      const value = this.target.values[name], shown = this.querySelector(`[data-field=${name}]`);
      if (!shown) return;  // the panel was not opened yet: start() shows them all
      shown.textContent = value;
      if (name !== 'grip') return;
      const mm = Number.isFinite(Number(value)) ? Number(value) : 0;
      this.grip.value = value;
      this.gripValue.textContent = `${mm.toFixed(1)} mm`;
      this.gripVisual.style.setProperty('--grip-gap', `${2 + Math.max(0, mm) * 0.8}px`);
    }

    showChoice(name: 'planner' | 'controller') {
      const select = this.querySelector<HTMLSelectElement>(`.${name}`), { names, value } = this.goals[name];
      if (!select) return;
      select.replaceChildren(...names.map((name) => {
        const option = element('option', '', name.replace('srf_moveit/', ''));
        option.value = name;
        return option;
      }));
      select.value = value;
    }

    showTrajectory(trajectory: Trajectory) {
      this.trajectory = trajectory;
      const { scrub } = this, { points, index, locked } = trajectory;
      if (!scrub) return;
      scrub.max = String(Math.max(0, points - 1));
      scrub.value = String(Math.min(index, Number(scrub.max)));
      scrub.disabled = locked;
    }

    @eventClickDelegateLight('[data-field]')
    async onField(event: Event) {
      const { target } = this, name = (event.target as HTMLElement).dataset.field as Field, [label, step] = FIELDS[name], value = target.values[name];
      const answer = this.ask(label, value), dialog = this.querySelector('dialog')!;
      dialog.querySelector('input')!.step = String(step);
      say(dialog.querySelector<HTMLElement>('.edit-current')!, t((tr) => `${tr(key('current_value'))}: ${value}`));
      say(dialog.querySelector<HTMLElement>('label > span')!, t(key('new_value')));
      const next = await answer;
      if (next === null) return;
      target.set(name, String(next));
      if (name === 'speed') return;
      target.follow = false;
      target.at = performance.now();
      this.goals.preview();
    }

    @eventInputDelegateLight('.grip')
    onGrip() {
      this.target.set('grip', this.grip.value);
      this.goals.preview();
    }

    @eventChangeDelegateLight('.planner')
    onPlanner(event: Event) { this.goals.planner.value = (event.target as HTMLSelectElement).value; }

    @eventChangeDelegateLight('.controller')
    onController(event: Event) { this.goals.controller.value = (event.target as HTMLSelectElement).value; }

    @eventChangeDelegateLight('.cartesian')
    onCartesian(event: Event) {
      this.goals.cartesian = (event.target as HTMLInputElement).checked;
      this.goals.preview();
    }

    @eventChangeDelegateLight('.workspace')
    onWorkspace(event: Event) { this.workspace = (event.target as HTMLInputElement).checked; }

    @eventClickDelegateLight('[data-mode]')
    onMode(event: Event) {
      const mode = this.target.mode = (event.target as HTMLElement).dataset.mode as Mode;
      for (const one of this.querySelectorAll<HTMLElement>('[data-mode]')) one.classList.toggle('primary', one.dataset.mode === mode);
    }

    @eventClickDelegateLight('[data-pose]')
    onPose(event: Event) { this.goals.pose((event.target as HTMLElement).closest<HTMLElement>('[data-pose]')!.dataset.pose!); }

    @eventClickDelegateLight('.current')
    onCurrent() { this.goals.current(); }

    @eventClickDelegateLight('.plan')
    onPlan() { this.goals.send(true); }

    @eventClickDelegateLight('.execute')
    onExecute() { this.goals.send(false); }

    @eventClickDelegateLight('.cancel')
    onCancel() { this.goals.cancel(); }

    @eventInputDelegateLight('.scrub')
    onScrub() { this.goals.scrub(() => Number(this.scrub!.value)); }
  }

  return tagName;
};
