// <recycling-manipulator>: the arm by hand: a slider, torque and reset for each joint, the poses the engine has, and a recording of what the hand did with the arm
import { elementDefine, eventClickDelegateLight, eventInputDelegateLight, onConnectedAfter, onConnectedBody, query } from '@dooboostore/simple-web-component';
import { say, t } from 'srf-viz/i18n';
import { button, numberDialog, setLevel } from 'srf-viz/util';
import { field } from './field.ts';

const DEG = 180 / Math.PI;
const NAMES = ['joint1', 'joint2', 'joint3', 'joint4', 'gripper_left_joint'];
const MOTORS = ['joint1', 'joint2', 'joint3', 'joint4', 'gripper'];
const GRIPPER = 4;
const RANGES = [[-180, 180], [-180, 180], [-180, 180], [-102.6, 117], [0, 27]];  // 도, 그리퍼는 mm. mission_policy.hpp kArmLower/Upper 와 같다 — joint4 만 원래 한계 (그리퍼가 팔뚝에 닿는다, 사용자 2026-12-11)
const FAULTS: [bit: number, name: string][] = [[1, 'voltage'], [4, 'overheat'], [8, 'encoder'], [16, 'electric_shock'], [32, 'overload']];  // Dynamixel 하드웨어 에러 비트
const RESET_MS = 2000;
const key = (name: string) => `recycling-ws.manipulator.${name}`;

export type ManipulatorHost = {
  onTopic(name: 'joint_states', callback: (message: SrfViz.Messages[7]) => void): () => void;
  onTopic(name: 'arm_status' | 'skills/status', callback: (message: SrfViz.Messages[2]) => void, options?: SrfViz.TopicOptions): () => void;
  rpc(method: 'arm/set_torque_joints', params: { mask: string }): Promise<unknown>;
  rpc(method: 'moveit/send_goal', params: { preset: string; plan_only: boolean; cartesian: boolean; grip: number }): Promise<{ accepted: boolean; error?: string }>;
  setArmTorque(on: boolean): unknown;
  /** 'all', or one motor */
  resetArm(motor: string): unknown;
  /** the arm and the mission: not the E-STOP, nothing is locked */
  stopArm(): unknown;
  beep(frequency: number, ms: number): unknown;
  sendJointState(topic: string, names: string[], positions: number[]): unknown;
} & SrfViz.Host;

export interface Manipulator extends HTMLElement { host: ManipulatorHost }

function copy(box: HTMLInputElement | HTMLTextAreaElement) {
  box.select();
  navigator.clipboard?.writeText(box.value).catch(() => document.execCommand('copy'));
}

export default (w: Window) => {
  const tagName = 'recycling-manipulator';
  if (w.customElements.get(tagName)) return tagName;

  @elementDefine(tagName, { window: w })
  class ManipulatorImpl extends w.HTMLElement implements Manipulator {
    host!: ManipulatorHost;
    @query('.status') private status!: HTMLElement;
    @query('.now') private now!: HTMLInputElement;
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
    private readonly torque = [true, true, true, true, true];  // 관절별 토크 (사용자 2026-12-10: 토크 먹힌 관절만 따로)
    private readonly poses = new Map<string, HTMLButtonElement>();
    private readonly output = [0, 0, 0, 0, 0];
    private readonly target = [0, 0, 0, 0, 0];
    private readonly measured = [0, 0, 0, 0];
    private moving = false;
    private servoUntil = 0;  // 이때까지 목표를 계속 보낸다 (arm_servo 는 입력이 0.5 s 끊기면 선다)
    private readonly faults: SrfViz.Said[] = ['', '', '', '', ''];
    private readonly celsius: number[] = [];
    private recording: { start: number; last: number; lines: number } | null = null;
    private countdown: { left: number; timer: number } | null = null;

    @onConnectedBody
    render() {
      return `
        <style>
          recycling-manipulator { display: contents; }
          recycling-manipulator .now { flex: 1; min-width: 0; font: 11px monospace; }
          recycling-manipulator .joint { padding: 6px 0; border-bottom: 1px solid #2c3440; }  /* 관절 줄마다 간격 · 구분선 (사용자 2026-12-10: 헷갈린다) */
          recycling-manipulator .joint > .value { cursor: pointer; }
          recycling-manipulator .joint > button { flex: none; padding: 2px 4px; font-size: 11px; }
          recycling-manipulator .joint > .torque { min-width: 34px; }
          recycling-manipulator .joint > .reset { min-width: 26px; }
          recycling-manipulator .record { margin-top: 8px; padding-top: 6px; border-top: 1px solid #3a4250; }
          recycling-manipulator .record > .muted { font-size: 11px; margin-bottom: 4px; }
          recycling-manipulator .record-state { font-size: 11px; align-self: center; }
          recycling-manipulator .record-box { width: 100%; box-sizing: border-box; font: 11px monospace; white-space: pre; display: none; }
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
      const { host } = this;
      this.ask = numberDialog(this);  // 값 숫자를 누르면 정확한 값을 넣는다 (사용자 2026-12-10)
      this.now.addEventListener('focus', () => this.now.select());
      say(this.servo, t(key('send_the_joint_sliders_to_arm_servo_off_teleop_as_before')), 'title');
      MOTORS.forEach((motor, index) => {
        say(this.jointPart(index, '.value'), t(key(index === GRIPPER ? 'press_to_type_the_opening_mm' : 'press_to_type_the_angle_deg')), 'title');
        say(this.jointPart(index, '.reset'), t((tr) => `${motor} ${tr(key('reset_only_clear_motor_error'))}`), 'title');
      });
      this.showTorque();
      host.registerTopic({ name: 'skills/status', kind: 2, qos: 'latched', source: 'Manipulator' }).catch(() => {});
      host.onTopic('skills/status', ({ data }) => {
        let poses: { name: string; title?: string }[];
        try { ({ poses } = JSON.parse(data)); } catch { return; }
        this.showPoses(Array.isArray(poses) ? poses : []);
      }, { kind: 2, qos: 'latched' });
      host.onTopic('joint_states', (message) => this.showJoints(message));
      host.onTopic('arm_status', (message) => this.showMotors(String(message?.data || '')));
      setInterval(() => this.tick(), 50);
    }

    private jointPart<E extends HTMLElement = HTMLElement>(index: number, selector: string) { return this.querySelector<E>(`.joint[data-index="${index}"] > ${selector}`)!; }
    private jointOf(event: Event) { return Number((event.target as HTMLElement).closest<HTMLElement>('.joint')!.dataset.index); }

    private showTorque() {
      const on = this.torque.some(Boolean);
      this.torqueAll.textContent = on ? 'Torque ON' : 'Torque OFF';
      this.torqueAll.classList.toggle('primary', on);
      this.torqueAll.classList.toggle('danger', !on);
      this.torque.forEach((held, index) => {
        const toggle = this.jointPart(index, '.torque');
        toggle.textContent = held ? 'T' : 'off';
        toggle.classList.toggle('danger', !held);
        say(toggle, t((tr) => `${NAMES[index]} ${tr(key('torque'))} ${tr(key(held ? 'on' : 'off_can_be_moved_by_hand'))} ${tr(key('press_to_change'))}`), 'title');
      });
    }

    private setAllTorque(on: boolean) {
      this.torque.fill(on);
      this.host.setArmTorque(on);
      this.showTorque();
    }

    private setTorque(index: number, on: boolean) {
      this.torque[index] = on;
      this.host.rpc('arm/set_torque_joints', { mask: this.torque.map((_, k) => (k === index ? (on ? '1' : '0') : '')).join(',') })
        .catch((error) => setLevel(this.status, t((tr) => `${tr(key('joint_torque'))}: ${error.message}`), 'bad'));
      this.showTorque();
    }

    @eventClickDelegateLight('.torque-all')
    onTorqueAll() {
      const on = !this.torque.some(Boolean);
      this.setAllTorque(on);
      if (!on) this.moving = false;
    }

    @eventClickDelegateLight('.joint > .torque')
    onTorque(event: Event) {
      const index = this.jointOf(event);
      this.setTorque(index, !this.torque[index]);
    }

    @eventClickDelegateLight('.stop-arm')
    onStopArm() {  // E-STOP 이 아니다: 팔과 미션을 멈추고 잠그지 않는다
      this.moving = false;
      this.host.stopArm();
      setLevel(this.status, t(key('stop_arm_keeping_the_current_pose')), 'warn');
    }

    // 자세 단추: 엔진이 알려 준 자세 목록 (skills/status 의 poses — artifacts/srf_recycling_ws/configs/poses/manipulator.json) 마다 하나. 자세가 늘면 viz 수정 없이 생긴다
    private showPoses(poses: { name: string; title?: string }[]) {
      for (const [name, one] of this.poses) if (!poses.some((pose) => pose.name === name)) {  // 엔진 목록에서 빠진 자세는 단추도 뺀다
        one.remove();
        this.poses.delete(name);
      }
      for (const { name, title } of poses) if (!this.poses.has(name)) {
        const one = button(this.actions, title || name, () => this.pose(name), this.poses.size === 0 ? 'primary' : '');
        say(one, t((tr) => `${name} ${tr(key('pose_moveit_preset'))}`), 'title');
        this.stopArm.before(one);
        this.poses.set(name, one);
      }
    }

    private async pose(name: string) {
      this.setAllTorque(true);
      try {
        const { accepted, error } = await this.host.rpc('moveit/send_goal', { preset: name, plan_only: false, cartesian: false, grip: -1 });
        this.moving = false;
        setLevel(this.status, t((tr) => (accepted ? `${name} → ${tr(key('moveit_running'))}` : `${tr(key('moveit_refused'))}: ${error || 'busy'}`)), accepted ? '' : 'warn');
      } catch (error) {
        setLevel(this.status, t((tr) => `${tr(key('moveit_failed'))}: ${(error as Error).message}`), 'bad');
      }
    }

    /** clears the errors of the motor, then its torque is switched on again */
    private reset(motor: string, pressed: HTMLButtonElement, torqueOn: () => void) {
      this.moving = false;
      this.host.resetArm(motor);
      setLevel(this.status, t((tr) => `reset(${motor}${tr(key('request'))}`), 'warn');
      pressed.disabled = true;
      setTimeout(() => {
        pressed.disabled = false;
        torqueOn();
      }, RESET_MS);
    }

    @eventClickDelegateLight('.reset-motor')
    onResetMotor() { this.reset(this.motor.value, this.resetMotor, () => this.setAllTorque(true)); }

    @eventClickDelegateLight('.joint > .reset')
    onReset(event: Event) {  // 그 모터만 (에러 난 관절만 — 사용자 2026-12-14)
      const index = this.jointOf(event);
      this.reset(MOTORS[index], this.jointPart<HTMLButtonElement>(index, '.reset'), () => this.setTorque(index, true));
    }

    // servo: 켜면 joint 슬라이더 목표를 arm_servo/joint_target 으로 바로 보낸다 — 부드럽게 따라가는 건 엔진 arm_servo (속도·가속 한계)
    @eventInputDelegateLight('.servo')
    onServo() { this.servoUntil = 0; }

    @eventInputDelegateLight('.speed')
    onSpeed() { this.speedValue.textContent = `${(Number(this.speed.value) / 100).toFixed(2)} rad/s`; }

    @eventInputDelegateLight('.joint > input')
    onSlide(event: Event) { this.slide(this.jointOf(event)); }

    @eventClickDelegateLight('.joint > .value')
    async onValue(event: Event) {
      const index = this.jointOf(event), range = this.jointPart<HTMLInputElement>(index, 'input'), [least, most] = RANGES[index];
      const value = await this.ask(index === GRIPPER ? t(key('gripper_opening_mm_0_27')) : t((tr) => `${MOTORS[index]} ${tr(key('angle_deg'))}, ${least} ~ ${most})`), Number(range.value));
      if (value === null) return;
      range.value = String(value);  // 범위 밖이면 슬라이더 끝으로
      this.slide(index);
    }

    // 컨트롤러는 바꿔 끼우지 않는다: 손 조작은 arm_joint_command_teleop (joint_state_mux 우선순위 100) 으로 보내 MoveIt (10) 을 잠깐 이긴다
    private slide(index: number) {
      const value = Number(this.jointPart<HTMLInputElement>(index, 'input').value);
      this.jointPart(index, '.value').textContent = `${value.toFixed(1)}${index === GRIPPER ? ' mm' : '°'}`;
      if (!this.torque[index]) this.setTorque(index, true);  // 이 관절만 켠다
      this.target[index] = index === GRIPPER ? value / 1000 : value / DEG;
      if (this.servo.checked && index !== GRIPPER) this.servoUntil = Date.now() + 8000;
      else this.moving = true;
    }

    private tick() {
      const { host, measured, target, output } = this;
      if (Date.now() < this.servoUntil) {
        // 닿으면 그만 보낸다 — arm_servo 가 서고 MoveIt 에 넘긴다
        if (measured.every((value, index) => Math.abs(value - target[index]) < 0.01)) this.servoUntil = 0;
        else host.sendJointState('arm_servo/joint_target', NAMES.slice(0, GRIPPER), target.slice(0, GRIPPER));
      }
      if (!this.moving) return;
      let moved = false;
      for (let index = 0; index < 5; ++index) {
        const delta = target[index] - output[index];
        const step = (index === GRIPPER ? 0.04 : Number(this.speed.value) / 100) * 0.05;
        if (Math.abs(delta) > step) {
          output[index] += Math.sign(delta) * step;
          moved = true;
        } else if (Math.abs(delta) > 1e-6) {
          output[index] = target[index];
          moved = true;
        }
      }
      if (!moved) {
        this.moving = false;
        return;
      }
      host.sendJointState('arm_joint_command_teleop', NAMES, output);
    }

    private showJoints(message: SrfViz.Messages[7]) {
      if (!message || !Array.isArray(message.names) || !Array.isArray(message.positions)) return;
      const { measured } = this;
      const joints = NAMES.map((name) => {
        const at = message.names.lastIndexOf(name);
        return { value: message.positions[at], amps: message.efforts?.[at] };  // 관절 부하: 모터 전류 (A, opencr_control)
      });
      for (let index = 0; index < GRIPPER; ++index) if (Number.isFinite(joints[index].value)) measured[index] = joints[index].value;
      const grip = joints[GRIPPER].value, gripMm = Number.isFinite(grip) ? (grip * 1000).toFixed(1) : '-';
      this.record(gripMm);
      if (this.moving || Date.now() < this.servoUntil) return;
      joints.forEach(({ value, amps }, index) => {
        if (!Number.isFinite(value)) return;
        this.output[index] = this.target[index] = value;
        const load = Math.abs(amps || 0), fault = this.faults[index], shown = this.jointPart(index, '.value');
        this.jointPart<HTMLInputElement>(index, 'input').value = index === GRIPPER ? String(Math.round(value * 1000)) : (value * DEG).toFixed(1);
        say(shown, t((tr) => `${index === GRIPPER ? `${gripMm} mm` : `${(value * DEG).toFixed(1)}°`}${Number.isFinite(amps) ? ` · ${load.toFixed(2)} A` : ''}${Number.isFinite(this.celsius[index]) ? ` · ${this.celsius[index]}°C` : ''}${fault ? ` · ⚠ ${tr(fault)}` : ''}`));
        shown.style.color = fault || load >= 1.0 ? '#ff6b6b' : load >= 0.5 ? '#ffb84d' : '';
      });
      if (document.activeElement !== this.now) {  // 지금 값 (복사용, 사용자 2026-12-10): 도 · rad (manipulator.json joints 꼴) · 그리퍼 — 누르고 있는 동안은 안 바꾼다
        this.now.value = `deg ${measured.map((value) => (value * DEG).toFixed(1)).join(', ')} | rad [${measured.map((value) => value.toFixed(4)).join(', ')}] | grip ${gripMm} mm`;
      }
      const angle = (index: number) => `j${index + 1} ${`${Math.round(this.output[index] * DEG)}`.padStart(4, ' ')}°`;
      setLevel(this.status, `${[0, 1, 2, 3].map(angle).join('  ')}  grip ${(this.output[GRIPPER] * 1000).toFixed(1).padStart(5, ' ')} mm`);
    }

    /** arm_status: err= · temp=, joint1~4 · gripper 순서. 관절 줄에 빨갛게 (사용자 2026-12-14) */
    private showMotors(text: string) {
      const error = /err=([^;]+)/.exec(text)?.[1], temperatures = /temp=([^;]+)/.exec(text)?.[1].split(',').map(Number) ?? [];
      for (let index = 0; index < 5; ++index) {
        const celsius = this.celsius[index] = temperatures[index];
        const bits = Number(error?.split(',')[index]);  // x = 모른다 (막 켰다)
        const names = Number.isFinite(bits) ? FAULTS.filter(([bit]) => bits & bit).map(([, name]) => key(name)) : [];
        if (celsius >= 70) names.push(`${celsius}°C`);  // XM430 한계 80°C
        this.faults[index] = names.length ? t((tr) => names.map((name) => tr(name)).join(' · ')) : '';
      }
      if (error && !/^[0x](,[0x])*$/.test(error)) setLevel(this.status, `ARM ERR ${error}  |  ${text}`, 'bad');
    }

    // 녹화 구역 (사용자 2026-12-10): 토크를 풀고 손으로 움직인 팔을 0.1 s 마다 글 상자에 한 줄씩 (도 단위) — 복사해서 자세 · 행동으로 쓴다
    //   바로 · 5 초 뒤 · 10 초 뒤 (손을 팔에 가져갈 시간). 녹화 중 · 카운트다운 중 다시 누르면 멈춘다
    private record(gripMm: string) {
      const { recording, measured, recordBox } = this;
      if (!recording || Date.now() - recording.last < 100) return;
      recording.last = Date.now();
      ++recording.lines;
      recordBox.value += `${((recording.last - recording.start) / 1000).toFixed(1).padStart(5, ' ')}s  ${measured.map((value, index) => `j${index + 1} ${(value * DEG).toFixed(1).padStart(6, ' ')}`).join('  ')}  grip ${gripMm}mm\n`;
      recordBox.scrollTop = recordBox.scrollHeight;
      say(this.recordState, t((tr) => `${tr(key('recording'))} ${recording.lines} ${tr(key('lines'))}`));
    }

    private startRecording() {
      this.countdown = null;
      this.recording = { start: Date.now(), last: 0, lines: 0 };
      this.recordBox.value = `# 팔 녹화 ${new Date().toLocaleString()} — 시각(s) · joint1~4 (도) · 그리퍼 (mm)\n`;
      this.recordBox.style.display = 'block';
      say(this.recordState, t(key('recording_0_lines')));
      this.host.beep(2000, 150);  // 로봇이 삑 — 손으로 움직이기 시작하라는 신호 (사용자 2026-12-10)
    }

    private stopRecording() {
      const { recording, countdown } = this;
      if (countdown) clearInterval(countdown.timer);
      if (recording) {
        this.recordBox.value += `# 끝 — ${recording.lines} 줄 (${((Date.now() - recording.start) / 1000).toFixed(1)} s)\n`;
        this.host.beep(1500, 100);  // 멈춤은 삑삑 (두 번)
        setTimeout(() => this.host.beep(1500, 100), 250);
      }
      say(this.recordState, recording ? t((tr) => `${tr(key('paused'))} — ${recording.lines} ${tr(key('lines'))}`) : t(key('cancel')));
      this.countdown = this.recording = null;
    }

    @eventClickDelegateLight('[data-record]')
    onRecord(event: Event) {
      const seconds = Number((event.target as HTMLElement).closest<HTMLElement>('[data-record]')!.dataset.record);
      if (this.recording || this.countdown) return this.stopRecording();
      if (!seconds) return this.startRecording();
      const later = () => {
        say(this.recordState, t((tr) => `${countdown.left} ${tr(key('s_later_recording'))}`));
        this.host.beep(1000, 80);  // 1 초마다 띵 (낮고 짧게)
      };
      const countdown = this.countdown = { left: seconds, timer: window.setInterval(() => {
        if (--countdown.left > 0) return later();
        clearInterval(countdown.timer);
        this.startRecording();
      }, 1000) };
      later();
    }

    @eventClickDelegateLight('.record-stop')
    onRecordStop() { this.stopRecording(); }

    @eventClickDelegateLight('.record-copy')
    onRecordCopy() { copy(this.recordBox); }

    @eventClickDelegateLight('.copy-now')
    onCopyNow() { copy(this.now); }

    @eventClickDelegateLight('.record-clear')
    onRecordClear() {
      if (this.recording) return;
      this.recordBox.value = '';
      this.recordBox.style.display = 'none';
      this.recordState.textContent = '';
    }
  }

  return tagName;
};
