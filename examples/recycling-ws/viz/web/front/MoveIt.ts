// <recycling-moveit>: the target in numbers, the planner and the buttons of the MoveIt panel. The tab with the arm is in moveit_view.ts
import { elementDefine, eventChangeDelegateLight, eventClickDelegateLight, eventInputDelegateLight, onConnectedAfter, onConnectedBody, query } from '@dooboostore/simple-web-component';
import { say, t } from 'srf-viz/i18n';
import { numberDialog, parseFields, setLevel } from 'srf-viz/util';
import { field } from './field.ts';
import type { ViewHost } from './moveit_view.ts';

const FIELDS = { x: ['X', 0.0001], y: ['Y', 0.0001], z: ['Z', 0.0001], pitch: ['Pitch', 0.01], grip: ['Grip', 0.1], speed: ['Speed ×', 0.1] } as const;
const MODES = { xy: 'XY', z: 'Z', pitch: 'Pitch', grip: 'Grip' } as const;
const key = (name: string) => `recycling-ws.moveit.${name}`;
type Field = keyof typeof FIELDS;
type Point = { x: number; y: number; z: number };

export type MoveItHost = {
  onTopic(name: 'moveit_status' | 'moveit_state' | 'moveit/planner_list' | 'moveit/controller_list', callback: (message: SrfViz.Messages[2]) => void): () => void;
  onEvent(name: 'moveit/feedback', callback: (params: { state?: string; progress?: number }) => void): () => void;
  latest(name: 'moveit_state'): SrfViz.Messages[2] | undefined;
  rpc(method: 'moveit/send_goal', params: Record<string, unknown>): Promise<{ accepted: boolean; goal_id: string; error?: string }>;
  rpc(method: 'moveit/cancel', params: { goal_id: string }): Promise<{ ok: boolean }>;
  rpc(method: 'moveit/scrub', params: { index: number }): Promise<unknown>;
  setArmTorque(on: boolean): unknown;
} & ViewHost;

export interface MoveIt extends HTMLElement {
  host: MoveItHost;
  /** m, degrees, the grip mm: as they stand on the buttons */
  readonly values: Readonly<Record<Field, string>>;
  set(field: Field, value: string): void;
  /** draw the reachable space */
  readonly workspace: boolean;
  /** what a drag of the target changes */
  readonly mode: keyof typeof MODES;
  /** What the target follows now. follow: the tip of the arm (첫 진입: 서버의 옛 target 대신 실제 TCP 에 마커) · dragging · hold: dragged, until the robot has the new target (holdKey = the one before) · at: when it was edited last (performance.now) · pitch: of the arm now */
  readonly edit: { follow: boolean; dragging: boolean; hold: boolean; holdKey: string; at: number; pitch: number };
  /** plans to the target a moment later, not while it is dragged */
  preview(): void;
}

export default (w: Window) => {
  const tagName = 'recycling-moveit';
  if (w.customElements.get(tagName)) return tagName;

  @elementDefine(tagName, { window: w })
  class MoveItImpl extends w.HTMLElement implements MoveIt {
    host!: MoveItHost;
    values: Record<Field, string> = { x: '0.334', y: '0', z: '0.318', pitch: '0', grip: '0', speed: '1' };
    workspace = true;
    mode: keyof typeof MODES = 'xy';
    readonly edit: MoveIt['edit'] = { follow: true, dragging: false, hold: false, holdKey: '', at: 0, pitch: 0 };
    @query('.status') private status!: HTMLElement;
    @query('.state') private state!: HTMLElement;
    @query('.planner') private planner!: HTMLSelectElement;
    @query('.controller') private controller!: HTMLSelectElement;
    @query('.cartesian') private cartesian!: HTMLInputElement;
    @query('.grip') private grip!: HTMLInputElement;
    @query('.moveit-grip-value') private gripValue!: HTMLElement;
    @query('.moveit-grip-visual') private gripVisual!: HTMLElement;
    @query('.scrub') private scrub!: HTMLInputElement;
    private ask!: ReturnType<typeof numberDialog>;
    private initialized = false;
    private goal = '';
    private previewTimer = 0;
    private scrubTimer = 0;

    @onConnectedBody
    render() {
      const choice = (label: string, inner: string) => `<div class="moveit-field"><label>${label}</label>${inner}</div>`;
      const select = (name: string, values: string[]) => `<select class="value-button ${name}">${values.map((value) => `<option value="srf_moveit/${value}">${value}</option>`).join('')}</select>`;
      return `
        <style>recycling-moveit { display: contents; }</style>
        ${field('status', 'status')}
        ${field('state', 'state')}
        <div class="moveit-grid">
          ${Object.entries(FIELDS).map(([name, [label]]) => choice(label, `<button type="button" class="value-button" data-field="${name}"></button>`)).join('')}
          ${choice('Planner', select('planner', ['CartesianPlanner', 'JointSpacePlanner']))}
          ${choice('Controller', select('controller', ['SimpleControllerManager']))}
          <label class="moveit-check"><input type="checkbox" class="cartesian" checked>Cartesian</label>
          <label class="moveit-check"><input type="checkbox" class="workspace" checked>${t(key('reachable_space'))}</label>
        </div>
        <div class="field"><label>grip</label><input type="range" class="grip" min="0" max="27" step="0.1" value="0"><div class="moveit-grip-visual"><span class="jaw"></span><span class="jaw"></span></div><div class="moveit-grip-value"></div></div>
        <div class="btn-row">${Object.entries(MODES).map(([mode, label]) => `<button type="button" data-mode="${mode}" class="${mode === this.mode ? 'primary' : ''}">${label}</button>`).join('')}</div>
        <div class="muted">${t(key('drag_mode_pick_an_item_then_drag_the_tcp_marker_pitch_down'))}</div>
        <div class="btn-row"><button type="button" data-pose="cruise">${t(key('drive_pose'))}</button><button type="button" class="primary" data-pose="stow">STOW</button></div>
        <div class="btn-row"><button type="button" class="current">Current</button><button type="button" class="plan">Plan</button><button type="button" class="execute primary">Execute</button><button type="button" class="cancel danger">Cancel</button></div>
        <div class="field"><label>trajectory</label><input type="range" class="scrub" min="0" max="0" value="0" disabled></div>
      `;
    }

    @onConnectedAfter
    start() {
      const { host } = this;
      this.ask = numberDialog(this);
      for (const name of Object.keys(FIELDS) as Field[]) {
        say(this.querySelector<HTMLElement>(`[data-field=${name}]`)!, t(key('click_to_edit')), 'title');
        this.set(name, this.values[name]);
      }
      host.onEvent('moveit/feedback', ({ state, progress }) => setLevel(this.status, `MoveIt: ${state || '-'} ${Math.round((progress || 0) * 100)}%`, 'warn'));
      host.onTopic('moveit_status', ({ data }) => {
        const text = data || '-';
        // 위치는 가까운데 pitch만 안 맞는 경우가 많다 — 4DOF wrist 한계.
        const ik = /IK 도달 불가 \(pos err ([\d.]+) m, pitch err ([\d.]+)°\)/.exec(text);
        const close = ik && Number(ik[1]) < 0.06 && Number(ik[2]) > 1;
        setLevel(this.status, t((tr) => `${text}${close ? ` — ${tr(key('position_reached_pose_pitch_limit_lower_the_pitch_or_pick_a'))}` : ''}`), /fail|error|reject|abort/i.test(text) ? 'bad' : /ok|done|succeed|ready|완료/i.test(text) ? 'ok' : 'warn');
      });
      host.onTopic('moveit/planner_list', ({ data }) => this.fill(this.planner, data));
      host.onTopic('moveit/controller_list', ({ data }) => this.fill(this.controller, data));
      host.onTopic('moveit_state', ({ data }) => this.show(parseFields(data)));
    }

    private fill(select: HTMLSelectElement, list: string) {
      const names = String(list || '').split(',').filter(Boolean), { value } = select;
      if (!names.length) return;
      select.replaceChildren(...names.map((name) => new Option(name.replace('srf_moveit/', ''), name)));
      select.value = names.includes(value) ? value : names[0];
    }

    set(name: Field, value: string) {
      this.values[name] = value;
      if (!this.firstElementChild) return;
      this.querySelector(`[data-field=${name}]`)!.textContent = value;
      if (name !== 'grip') return;
      const mm = Number.isFinite(Number(value)) ? Number(value) : 0;
      this.grip.value = value;
      this.gripValue.textContent = `${mm.toFixed(1)} mm`;
      this.gripVisual.style.setProperty('--grip-gap', `${2 + Math.max(0, mm) * 0.8}px`);
    }

    private show(now: Map<string, string>) {
      const { edit, scrub } = this;
      const tcp = now.get('tcp') || '-', pitch = now.get('pitch') || '-', grip = now.get('grip') || '-';
      const points = Number(now.get('points') || 0), executing = now.get('executing') === '1', hasPlan = now.get('has_plan') === '1';
      if (Number.isFinite(Number(pitch))) edit.pitch = Number(pitch);
      setLevel(this.state, `tcp ${tcp} · pitch ${pitch}° · grip ${grip} mm · points ${points}${executing ? ' · executing' : hasPlan ? ' · plan ready' : ''}`, executing ? 'warn' : hasPlan ? 'ok' : '');
      scrub.max = String(Math.max(0, points - 1));
      scrub.value = String(Math.min(Number(now.get('index') || 0), Number(scrub.max)));
      scrub.disabled = executing || !hasPlan || points <= 1;
      const at = tcp.split(',').map(Number);
      if (!(edit.follow || !this.initialized) || at.length < 3 || !at.every(Number.isFinite)) return;
      (['x', 'y', 'z'] as const).forEach((axis, i) => this.set(axis, String(at[i])));
      if (Number.isFinite(Number(pitch))) this.set('pitch', pitch);
      if (Number.isFinite(Number(grip))) this.set('grip', grip);
      this.initialized = true;
    }

    private async sendGoal(planOnly: boolean, preset = '') {
      const { edit, values } = this;
      if (edit.follow) {
        // 첫 진입 후 필드를 건드리지 않았으면 지금 TCP를 목표로 삼는다.
        const tcp = this.host.urdfLinkFrames().find(({ name }) => name === 'end_effector_link')?.point as unknown as Point | undefined;  // point 는 [x, y, z] 라 x · y · z 가 비어 나간다: 옮기기 전 화면도 그랬다. 고칠지는 사용자가 정한다
        if (tcp) {
          (['x', 'y', 'z'] as const).forEach((axis) => this.set(axis, String(tcp[axis])));
          this.set('pitch', String(edit.pitch));
        }
      }
      edit.follow = false;
      try {
        const { accepted, goal_id, error } = await this.host.rpc('moveit/send_goal', {
          x: Number(values.x), y: Number(values.y), z: Number(values.z), pitch: Number(values.pitch), grip: Number(values.grip), speed: Number(values.speed) || 1.0,
          planner_id: this.planner.value, controller: this.controller.value, cartesian: this.cartesian.checked, plan_only: planOnly, ...(preset && { preset }),
        });
        if (!accepted) return setLevel(this.status, t((tr) => `MoveIt: ${error || tr(key('goal_refused'))}`), 'warn');
        this.goal = goal_id;
        setLevel(this.status, t(key(planOnly ? 'plan_request' : 'execute_request')), 'warn');
      } catch (error) {
        setLevel(this.status, t((tr) => `${tr('recycling-ws.manipulator.moveit_failed')}: ${(error as Error).message}`), 'bad');
      }
    }

    preview() {
      if (this.edit.dragging) return;
      clearTimeout(this.previewTimer);
      this.previewTimer = window.setTimeout(() => this.sendGoal(true), 180);
    }

    @eventClickDelegateLight('[data-field]')
    async onField(event: Event) {
      const name = (event.target as HTMLElement).dataset.field as Field, [label, step] = FIELDS[name], value = this.values[name];
      const answer = this.ask(label, value), dialog = this.querySelector('dialog')!;
      dialog.querySelector('input')!.step = String(step);
      say(dialog.querySelector<HTMLElement>('.edit-current')!, t((tr) => `${tr(key('current_value'))}: ${value}`));
      say(dialog.querySelector<HTMLElement>('label > span')!, t(key('new_value')));
      const next = await answer;
      if (next === null) return;
      this.set(name, String(next));
      if (name === 'speed') return;
      this.edit.follow = false;
      this.edit.at = performance.now();
      this.preview();
    }

    @eventInputDelegateLight('.grip')
    onGrip() {
      this.set('grip', this.grip.value);
      this.preview();
    }

    @eventChangeDelegateLight('.cartesian')
    onCartesian() { this.preview(); }

    @eventChangeDelegateLight('.workspace')
    onWorkspace(event: Event) { this.workspace = (event.target as HTMLInputElement).checked; }

    @eventClickDelegateLight('[data-mode]')
    onMode(event: Event) {
      this.mode = (event.target as HTMLElement).dataset.mode as keyof typeof MODES;
      for (const one of this.querySelectorAll<HTMLElement>('[data-mode]')) one.classList.toggle('primary', one.dataset.mode === this.mode);
    }

    @eventClickDelegateLight('[data-pose]')
    onPose(event: Event) {  // 컨트롤러 전환 없음 — joint_state_mux 가 MoveIt · 손 조작을 고른다
      const preset = (event.target as HTMLElement).closest<HTMLElement>('[data-pose]')!.dataset.pose!;
      this.edit.follow = false;
      this.host.setArmTorque(true);
      this.sendGoal(false, preset);
    }

    @eventClickDelegateLight('.current')
    onCurrent() {
      Object.assign(this.edit, { hold: false, at: 0, follow: true });
      const now = parseFields(this.host.latest('moveit_state')?.data), tcp = (now.get('tcp') || '0,0,0').split(',').map(Number);
      (['x', 'y', 'z'] as const).forEach((axis, i) => this.set(axis, String(tcp[i] || 0)));
      this.set('pitch', String(Number(now.get('pitch')) || 0));
      this.set('grip', String(Number(now.get('grip')) || 0));
      this.preview();
    }

    @eventClickDelegateLight('.plan')
    onPlan() { this.sendGoal(true); }

    @eventClickDelegateLight('.execute')
    onExecute() { this.sendGoal(false); }

    @eventClickDelegateLight('.cancel')
    async onCancel() {
      try {
        const { ok } = await this.host.rpc('moveit/cancel', { goal_id: this.goal });
        setLevel(this.status, t(key(ok ? 'cancel_request' : 'no_goal_to_cancel')), ok ? 'warn' : 'bad');
      } catch (error) {
        setLevel(this.status, t((tr) => `${tr(key('cancel_failed'))}: ${(error as Error).message}`), 'bad');
      }
    }

    @eventInputDelegateLight('.scrub')
    onScrub() {
      clearTimeout(this.scrubTimer);
      this.scrubTimer = window.setTimeout(() => {
        this.host.rpc('moveit/scrub', { index: Number(this.scrub.value) }).catch((error: Error) => setLevel(this.status, t((tr) => `${tr(key('preview_failed'))}: ${error.message}`), 'bad'));
      }, 60);
    }
  }

  return tagName;
};
