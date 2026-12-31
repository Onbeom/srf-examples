// <recycling-ws-manipulator>: the arm by hand: a slider, torque and reset for each joint, the poses the engine has, and a recording of what the hand did with the arm
import { elementDefine, eventClickDelegateLight, eventInputDelegateLight, onConnectedAfter, onConnectedBody, query } from '@dooboostore/simple-web-component';
import { say, t } from 'srf-viz/i18n';
import { button, numberDialog } from 'srf-viz/util';
import { field } from '../field.ts';
import { Lines } from '../Lines.ts';
import type { HandControl } from './HandControl.ts';
import type { HandRecording, RecordSheet } from './HandRecording.ts';
import { DEG, GRIPPER, MOTORS, NAMES, RANGES } from './joints.ts';
import type { Torque } from './Torque.ts';

const key = (name: string) => `recycling-ws.manipulator.${name}`;
export interface Pose { name: string; title?: string }
/** one joint as the arm says it: rad (the gripper m), A, °C, '' = no fault */
export interface JointLine { value: number; amps?: number; celsius: number; fault: SrfViz.Said }
/** now: the values to copy */
export interface ArmLines { joints: JointLine[]; gripMm: string; now: string }

export interface Manipulator extends HTMLElement, RecordSheet {
  control: HandControl;
  torque: Torque;
  recording: HandRecording;
  tell(text: SrfViz.Said, level?: string): void;
  showTorque(): void;
  showPoses(poses: Pose[]): void;
  showArm(lines: ArmLines): void;
  /** a slider that is held is let go: the hand has to press it anew */
  letGo(): void;
}

export default (w: SrfViz.Host['window']) => {
  const tagName = 'recycling-ws-manipulator';
  if (w.customElements.get(tagName)) return tagName;

  @elementDefine(tagName, { window: w })
  class ManipulatorImpl extends w.HTMLElement implements Manipulator {
    control!: HandControl;
    torque!: Torque;
    recording!: HandRecording;
    @query('.now') private now!: HTMLInputElement | null;
    @query('.actions') private actions!: HTMLElement;
    @query('.torque-all') private torqueAll!: HTMLButtonElement;
    @query('.stop-arm') private stopArm!: HTMLButtonElement;
    @query('.motor') private motor!: HTMLSelectElement;
    @query('.reset-motor') private resetMotor!: HTMLButtonElement;
    @query('.servo') private servo!: HTMLInputElement;
    @query('.speed') private speed!: HTMLInputElement;
    @query('.speed-value') private speedValue!: HTMLElement;
    @query('.record-state') private recordState!: HTMLElement;
    @query('.record-box') private recordBox!: HTMLTextAreaElement;
    private ask!: ReturnType<typeof numberDialog>;
    private readonly lines = new Lines(this);
    private readonly buttons = new Map<string, HTMLButtonElement>();
    private poses: Pose[] = [];
    private arm: ArmLines | null = null;
    /** how often another robot was chosen */
    private gone = 0;

    @onConnectedBody
    render() {
      return `
        <style>
          recycling-ws-manipulator { display: contents; }
          recycling-ws-manipulator .now { flex: 1; min-width: 0; font: 11px monospace; }
          recycling-ws-manipulator .joint { padding: 6px 0; border-bottom: 1px solid #2c3440; }  /* 관절 줄마다 간격 · 구분선 (사용자 2026-12-10: 헷갈린다) */
          recycling-ws-manipulator .joint > .value { cursor: pointer; }
          recycling-ws-manipulator .joint > button { flex: none; padding: 2px 4px; font-size: 11px; }
          recycling-ws-manipulator .joint > .torque { min-width: 34px; }
          recycling-ws-manipulator .joint > .reset { min-width: 26px; }
          recycling-ws-manipulator .record { margin-top: 8px; padding-top: 6px; border-top: 1px solid #3a4250; }
          recycling-ws-manipulator .record > .muted { font-size: 11px; margin-bottom: 4px; }
          recycling-ws-manipulator .record-state { font-size: 11px; align-self: center; }
          recycling-ws-manipulator .record-box { width: 100%; box-sizing: border-box; font: 11px monospace; white-space: pre; display: none; }
        </style>
        ${field('status nowrap', 'arm')}
        <div class="btn-row"><input type="text" class="now" readonly><button type="button" class="copy-now">${t(key('copy'))}</button></div>
        <div class="btn-row actions"><button type="button" class="torque-all primary">Torque ON</button><button type="button" class="stop-arm danger">${t(key('stop_arm'))}</button></div>
        <div class="field"><select class="motor">${['all', ...MOTORS].map((motor) => `<option>${motor}</option>`).join('')}</select><button type="button" class="reset-motor">Reset (AR)</button></div>
        <div class="field"><label>servo</label><input type="checkbox" class="servo"></div>
        ${MOTORS.map((motor, index) => `
          <div class="field joint" data-index="${index}">
            <label>${motor}</label><input type="range" min="${RANGES[index][0]}" max="${RANGES[index][1]}" step="0.1" value="0"><div class="value">${index === GRIPPER ? '0.0 mm' : '0.0°'}</div>
            <button type="button" class="torque">T</button><button type="button" class="reset">R</button>
          </div>`).join('')}
        <div class="field"><label>speed</label><input type="range" class="speed" min="10" max="80" value="35"><div class="value speed-value">0.35 rad/s</div></div>
        <div class="record">
          <div class="muted">${t(key('record'))}</div>
          <div class="btn-row">
            <button type="button" class="primary" data-record="0">${t(key('record_now'))}</button>
            <button type="button" data-record="5">${t(key('5_s_later'))}</button>
            <button type="button" data-record="10">${t(key('10_s_later'))}</button>
            <button type="button" class="record-stop danger">${t(key('stop'))}</button>
            <button type="button" class="record-copy">${t(key('copy'))}</button>
            <button type="button" class="record-clear">${t(key('clear'))}</button>
            <span class="muted record-state"></span>
          </div>
          <textarea class="record-box" rows="10" spellcheck="false"></textarea>
        </div>
      `;
    }

    @onConnectedAfter
    start() {
      const now = this.now!;
      this.ask = numberDialog(this);  // 값 숫자를 누르면 정확한 값을 넣는다 (사용자 2026-12-10)
      now.addEventListener('focus', () => now.select());
      say(this.servo, t(key('send_the_joint_sliders_to_arm_servo_off_teleop_as_before')), 'title');
      MOTORS.forEach((motor, index) => {
        say(this.jointPart(index, '.value'), t(key(index === GRIPPER ? 'press_to_type_the_opening_mm' : 'press_to_type_the_angle_deg')), 'title');
        say(this.jointPart(index, '.reset'), t((tr) => `${motor} ${tr(key('reset_only_clear_motor_error'))}`), 'title');
      });
      this.showTorque();
      this.showPoses(this.poses);
      if (this.arm) this.showArm(this.arm);
      this.lines.draw();
    }

    tell(text: SrfViz.Said, level = '') { this.lines.tell('status', text, level); }

    private jointPart<E extends HTMLElement = HTMLElement>(index: number, selector: string) { return this.querySelector<E>(`.joint[data-index="${index}"] > ${selector}`)!; }
    private jointOf(event: Event) { return Number((event.target as HTMLElement).closest<HTMLElement>('.joint')!.dataset.index); }

    showTorque() {
      if (!this.now) return;  // the panel was not opened yet: start() shows it
      const { held, any } = this.torque;
      this.torqueAll.textContent = any ? 'Torque ON' : 'Torque OFF';
      this.torqueAll.classList.toggle('primary', any);
      this.torqueAll.classList.toggle('danger', !any);
      held.forEach((on, index) => {
        const toggle = this.jointPart(index, '.torque');
        toggle.textContent = on ? 'T' : 'off';
        toggle.classList.toggle('danger', !on);
        say(toggle, t((tr) => `${NAMES[index]} ${tr(key('torque'))} ${tr(key(on ? 'on' : 'off_can_be_moved_by_hand'))} ${tr(key('press_to_change'))}`), 'title');
      });
    }

    // 자세 단추: 엔진이 알려 준 자세 목록 (skills/status 의 poses — artifacts/srf_recycling_ws/configs/poses/manipulator.json) 마다 하나. 자세가 늘면 viz 수정 없이 생긴다
    showPoses(poses: Pose[]) {
      this.poses = poses;
      const { buttons } = this;
      if (!this.now) return;
      for (const [name, one] of buttons) if (!poses.some((pose) => pose.name === name)) {  // 엔진 목록에서 빠진 자세는 단추도 뺀다
        one.remove();
        buttons.delete(name);
      }
      for (const { name, title } of poses) if (!buttons.has(name)) {
        const one = button(this.actions, title || name, () => this.control.pose(name), buttons.size === 0 ? 'primary' : '');
        say(one, t((tr) => `${name} ${tr(key('pose_moveit_preset'))}`), 'title');
        this.stopArm.before(one);
        buttons.set(name, one);
      }
    }

    showArm(lines: ArmLines) {
      this.arm = lines;
      const { now } = this;
      if (!now) return;
      lines.joints.forEach(({ value, amps, celsius, fault }, index) => {
        if (!Number.isFinite(value)) return;
        const load = Math.abs(amps || 0), shown = this.jointPart(index, '.value');
        this.jointPart<HTMLInputElement>(index, 'input').value = index === GRIPPER ? String(Math.round(value * 1000)) : (value * DEG).toFixed(1);
        say(shown, t((tr) => `${index === GRIPPER ? `${lines.gripMm} mm` : `${(value * DEG).toFixed(1)}°`}${Number.isFinite(amps) ? ` · ${load.toFixed(2)} A` : ''}${Number.isFinite(celsius) ? ` · ${celsius}°C` : ''}${fault ? ` · ⚠ ${tr(fault)}` : ''}`));
        shown.style.color = fault || load >= 1.0 ? '#ff6b6b' : load >= 0.5 ? '#ffb84d' : '';  // 관절 줄에 빨갛게 (사용자 2026-12-14)
      });
      if (w.document.activeElement !== now) now.value = lines.now;  // 누르고 있는 동안은 안 바꾼다
    }

    letGo() {
      ++this.gone;
      for (const slider of this.querySelectorAll<HTMLInputElement>('.joint > input')) {  // the hand has one that is not on the page any more
        const next = slider.cloneNode() as HTMLInputElement;
        next.value = slider.value;
        slider.replaceWith(next);
      }
    }

    @eventClickDelegateLight('.torque-all')
    onTorqueAll() { this.control.switchTorque(); }

    @eventClickDelegateLight('.joint > .torque')
    onTorque(event: Event) {
      const index = this.jointOf(event);
      this.torque.one(index, !this.torque.held[index]);
    }

    @eventClickDelegateLight('.stop-arm')
    onStopArm() { this.control.stop(); }

    @eventClickDelegateLight('.reset-motor')
    onResetMotor() { this.wait(this.resetMotor, this.control.reset(this.motor.value)); }

    @eventClickDelegateLight('.joint > .reset')
    onReset(event: Event) {
      const index = this.jointOf(event);
      this.wait(this.jointPart<HTMLButtonElement>(index, '.reset'), this.control.resetOne(index));
    }

    private async wait(pressed: HTMLButtonElement, done: Promise<void>) {
      pressed.disabled = true;
      await done;
      pressed.disabled = false;
    }

    @eventInputDelegateLight('.servo')
    onServo() { this.control.switchServo(this.servo.checked); }

    @eventInputDelegateLight('.speed')
    onSpeed() {
      this.control.speed = Number(this.speed.value) / 100;
      this.speedValue.textContent = `${this.control.speed.toFixed(2)} rad/s`;
    }

    @eventInputDelegateLight('.joint > input')
    onSlide(event: Event) { this.slide(this.jointOf(event)); }

    @eventClickDelegateLight('.joint > .value')
    async onValue(event: Event) {
      const index = this.jointOf(event), range = this.jointPart<HTMLInputElement>(index, 'input'), [least, most] = RANGES[index], { gone } = this;
      const value = await this.ask(index === GRIPPER ? t(key('gripper_opening_mm_0_27')) : t((tr) => `${MOTORS[index]} ${tr(key('angle_deg'))}, ${least} ~ ${most})`), Number(range.value));
      if (value === null || gone !== this.gone) return;  // it was meant for the robot before
      range.value = String(value);  // 범위 밖이면 슬라이더 끝으로
      this.slide(index);
    }

    private slide(index: number) {
      const value = Number(this.jointPart<HTMLInputElement>(index, 'input').value);
      this.jointPart(index, '.value').textContent = `${value.toFixed(1)}${index === GRIPPER ? ' mm' : '°'}`;
      this.control.slide(index, value);
    }

    // ---- 녹화 구역 ----
    begin(head: string) {
      this.recordBox.value = head;
      this.recordBox.style.display = 'block';
    }

    add(line: string, scroll: boolean) {
      this.recordBox.value += line;
      if (scroll) this.recordBox.scrollTop = this.recordBox.scrollHeight;
    }

    tellRecord(text: SrfViz.Said) { say(this.recordState, text); }

    @eventClickDelegateLight('[data-record]')
    onRecord(event: Event) { this.recording.press(Number((event.target as HTMLElement).closest<HTMLElement>('[data-record]')!.dataset.record)); }

    @eventClickDelegateLight('.record-stop')
    onRecordStop() { this.recording.stop(); }

    @eventClickDelegateLight('.record-copy')
    onRecordCopy() { this.copy(this.recordBox); }

    @eventClickDelegateLight('.copy-now')
    onCopyNow() { this.copy(this.now!); }

    private copy(box: HTMLInputElement | HTMLTextAreaElement) {
      box.select();
      w.navigator.clipboard?.writeText(box.value).catch(() => w.document.execCommand('copy'));
    }

    @eventClickDelegateLight('.record-clear')
    onRecordClear() {
      if (this.recording.on) return;
      this.recordBox.value = '';
      this.recordBox.style.display = 'none';
      this.recordState.textContent = '';
    }
  }

  return tagName;
};
