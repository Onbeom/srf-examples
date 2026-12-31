import { t } from 'srf-viz/i18n';
import { HandControl } from './HandControl.ts';
import { HandRecording } from './HandRecording.ts';
import { DEG, GRIPPER, gripMmOf, jointsOf } from './joints.ts';
import defineManipulator, { type Manipulator } from './Manipulator.ts';
import type { ManipulatorHost } from './ManipulatorHost.ts';
import { Motors } from './Motors.ts';
import { Torque } from './Torque.ts';

/** 손으로 팔을 움직이는 패널. 가려져 있어도 듣는다: 슬라이더의 다음 움직임은 지금 팔 자리에서 시작한다 */
export class ManipulatorPlugin implements SrfViz.PluginDefinition {
  private readonly panel: Manipulator;
  private readonly control: HandControl;
  private readonly recording: HandRecording;
  private readonly motors = new Motors();
  readonly menu: SrfViz.PluginMenu<Manipulator>;

  constructor(host: ManipulatorHost) {
    const { window } = host, panel = this.panel = window.document.createElement(defineManipulator(window)) as Manipulator;
    const torque = new Torque(host, () => panel.showTorque(), (error) => panel.tell(t((tr) => `${tr('recycling-ws.manipulator.joint_torque')}: ${error.message}`), 'bad'));
    this.control = new HandControl(host, torque, (text, level) => panel.tell(text, level));
    this.recording = new HandRecording(host, panel);
    Object.assign(panel, { control: this.control, torque, recording: this.recording });
    this.menu = { title: 'Manipulator', factory: panel };
    host.registerTopic({ name: 'skills/status', kind: 2, qos: 'latched', source: 'Manipulator' }).catch(() => {});
    host.subscribe('skills/status', ({ data }) => {
      let poses: { name: string; title?: string }[];
      try { ({ poses } = JSON.parse(data)); } catch { return; }
      panel.showPoses(Array.isArray(poses) ? poses : []);
    }, { kind: 2, qos: 'latched' });
    host.references.subscribe(() => {
      this.control.release();
      panel.letGo();
    });
    host.subscribe('joint_states', (message) => this.hearJoints(message));
    host.subscribe('arm_status', (message) => {
      const text = String(message?.data || ''), error = this.motors.hear(text);
      if (error) panel.tell(`ARM ERR ${error}  |  ${text}`, 'bad');
    });
  }

  private hearJoints(message: SrfViz.Messages[7]) {
    const { control, control: { measured, output }, motors: { celsius, faults } } = this, joints = jointsOf(message);
    if (!joints) return;
    const gripMm = gripMmOf(joints);
    control.measure(joints);
    this.recording.hear(measured, gripMm);
    if (control.busy) return;
    control.follow(joints);
    const angle = (index: number) => `j${index + 1} ${`${Math.round(output[index] * DEG)}`.padStart(4, ' ')}°`;
    this.panel.showArm({
      joints: joints.map(({ value, amps }, index) => ({ value, amps, celsius: celsius[index], fault: faults[index] })), gripMm,
      // 지금 값 (복사용, 사용자 2026-12-10): 도 · rad (manipulator.json joints 꼴) · 그리퍼
      now: `deg ${measured.map((value) => (value * DEG).toFixed(1)).join(', ')} | rad [${measured.map((value) => value.toFixed(4)).join(', ')}] | grip ${gripMm} mm`,
    });
    this.panel.tell(`${[0, 1, 2, 3].map(angle).join('  ')}  grip ${(output[GRIPPER] * 1000).toFixed(1).padStart(5, ' ')} mm`);
  }
}
