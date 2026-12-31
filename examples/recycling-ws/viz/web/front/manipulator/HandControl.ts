import { t } from 'srf-viz/i18n';
import { progressText } from '../moveit/MoveItHost.ts';
import { GRIPPER, MOTORS, NAMES, DEG, type Joint } from './joints.ts';
import type { ManipulatorHost } from './ManipulatorHost.ts';
import type { Torque } from './Torque.ts';

const RESET_MS = 2000;
const key = (name: string) => `recycling-ws.manipulator.${name}`;

/** What the hand asks of the arm: the sliders, the poses, stop, and clearing the errors of a motor. It goes on while another tab is open */
export class HandControl {
  /** servo: joint 슬라이더 목표를 arm_servo/joint_target 으로 바로 보낸다 — 부드럽게 따라가는 건 엔진 arm_servo (속도·가속 한계) */
  private servo = false;
  /** 이때까지 목표를 계속 보낸다 (arm_servo 는 입력이 0.5 s 끊기면 선다) */
  private servoUntil = 0;
  /** of the sliders, rad/s */
  speed = 0.35;
  private moving = false;
  /** another robot was chosen, and it has not said yet where its arm is */
  private unheard = false;
  readonly output = [0, 0, 0, 0, 0];
  readonly measured = [0, 0, 0, 0];
  private readonly target = [0, 0, 0, 0, 0];

  constructor(private readonly host: ManipulatorHost, private readonly torque: Torque, private readonly tell: (text: SrfViz.Said, level: string) => void) {
    host.window.setInterval(() => this.tick(), 50);
  }

  /** the sliders move the arm: they do not follow it */
  get busy() { return this.moving || Date.now() < this.servoUntil; }

  measure(joints: Joint[]) {
    for (let index = 0; index < GRIPPER; ++index) if (Number.isFinite(joints[index].value)) this.measured[index] = joints[index].value;
  }

  /** the next move of a slider starts here */
  follow(joints: Joint[]) {
    this.unheard = false;
    joints.forEach(({ value }, index) => { if (Number.isFinite(value)) this.output[index] = this.target[index] = value; });
  }

  /** 다른 로봇을 골랐다: 앞 로봇의 자세로 가던 것이 새 로봇의 팔로 가지 않게 한다 (사용자 2026-12-31) */
  release() {
    this.moving = false;
    this.servoUntil = 0;
    this.unheard = true;
  }

  switchServo(on: boolean) {
    this.servo = on;
    this.servoUntil = 0;
  }

  // 컨트롤러는 바꿔 끼우지 않는다: 손 조작은 arm_joint_command_teleop (joint_state_mux 우선순위 100) 으로 보내 MoveIt (10) 을 잠깐 이긴다
  /** value: degrees, the gripper mm */
  slide(index: number, value: number) {
    if (this.unheard) return;
    if (!this.torque.held[index]) this.torque.one(index, true);  // 이 관절만 켠다
    this.target[index] = index === GRIPPER ? value / 1000 : value / DEG;
    if (this.servo && index !== GRIPPER) this.servoUntil = Date.now() + 8000;
    else this.moving = true;
  }

  /** all the joints on or off */
  switchTorque() {
    const on = !this.torque.any;
    this.torque.all(on);
    if (!on) this.moving = false;
  }

  /** E-STOP 이 아니다: 팔과 미션을 멈추고 잠그지 않는다 */
  stop() {
    this.moving = false;  // servoUntil 은 그대로 남는다: 옮기기 전 화면도 그랬다. 고칠지는 사용자가 정한다
    this.host.stopArm();
    this.tell(t(key('stop_arm_keeping_the_current_pose')), 'warn');
  }

  async pose(name: string) {
    this.torque.all(true);
    try {
      const { accepted, error } = await this.host.sendGoal('moveit/send_goal', { preset: name, plan_only: false, cartesian: false, grip: -1 },
        { feedback: (now) => this.tell(`${name} → MoveIt: ${progressText(now)}`, '') });
      this.moving = false;
      this.tell(t((tr) => (accepted ? `${name} → ${tr(key('moveit_running'))}` : `${tr(key('moveit_refused'))}: ${error || 'busy'}`)), accepted ? '' : 'warn');
    } catch (error) {
      this.tell(t((tr) => `${tr(key('moveit_failed'))}: ${(error as Error).message}`), 'bad');
    }
  }

  /** clears the errors of the motor ('all', or one), then the torque of all is switched on again */
  async reset(motor: string) {
    if (await this.clearErrors(motor)) this.torque.all(true);
  }

  /** 그 모터만 (에러 난 관절만 — 사용자 2026-12-14) */
  async resetOne(index: number) {
    if (await this.clearErrors(MOTORS[index])) this.torque.one(index, true);
  }

  /** whether it is still the same robot when that is done */
  private clearErrors(motor: string) {
    const robot = this.host.reference();
    this.moving = false;
    this.host.resetArm(motor);
    this.tell(t((tr) => `reset(${motor}${tr(key('request'))}`), 'warn');
    return new Promise<boolean>((done) => { this.host.window.setTimeout(() => done(this.host.reference() === robot), RESET_MS); });
  }

  private tick() {
    const { host, measured, target, output } = this;
    if (Date.now() < this.servoUntil) {
      // 닿으면 그만 보낸다 — arm_servo 가 서고 MoveIt 에 넘긴다
      if (measured.every((value, index) => Math.abs(value - target[index]) < 0.01)) this.servoUntil = 0;
      else host.publishJointState('arm_servo/joint_target', NAMES.slice(0, GRIPPER), target.slice(0, GRIPPER));
    }
    if (!this.moving) return;
    let moved = false;
    for (let index = 0; index < 5; ++index) {
      const delta = target[index] - output[index];
      const step = (index === GRIPPER ? 0.04 : this.speed) * 0.05;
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
    host.publishJointState('arm_joint_command_teleop', NAMES, output);
  }
}
