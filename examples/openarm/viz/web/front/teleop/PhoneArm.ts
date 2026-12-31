import { t } from 'srf-viz/i18n';
import definePhoneMotion, { type PhoneMotion } from './PhoneMotion.ts';
import type { PhoneTeleopHost } from './PhoneTeleopHost.ts';

const GOAL_MS = 500;
const fresh = <Goal extends { at: number }>(goal: Goal | null) => (goal && performance.now() - goal.at < GOAL_MS ? goal : null);

/** one phone and the arm it moves: its picture (PhoneMotion.ts), and where it wants the arm, for the scene (ArmScene.ts) */
export class PhoneArm {
  readonly side: 'left' | 'right';
  readonly motion: PhoneMotion;
  /** why the arm cannot get where the phone points, '' = it can */
  unreachable = '';
  private wanted: { pose: SrfViz.Messages[12]['pose']; at: number } | null = null;
  private target: { joints: Map<string, number>; at: number } | null = null;

  constructor(host: PhoneTeleopHost, readonly phone: string, controller: string) {
    this.side = controller.startsWith('left') ? 'left' : 'right';
    this.motion = host.window.document.createElement(definePhoneMotion(host.window)) as PhoneMotion;
    this.motion.phone = phone;
    this.motion.arm = t(`openarm-srf.arms.${this.side}`);
    host.subscribe(`${phone}/target_pose`, ({ pose }) => { this.wanted = { pose, at: performance.now() }; });
    host.subscribe(`${phone}/target_joint_states`, ({ names, positions }) => { this.target = { joints: new Map(names.map((name, i) => [name, positions[i]])), at: performance.now() }; });
    host.subscribe(`${phone}/imu/data`, (message) => this.motion.imu(message));
  }

  /** where the phone wants the hand, null = it does not say so now */
  get pose() { return fresh(this.wanted)?.pose ?? null; }
  /** the joints the arm is on its way to, null = nobody says so now */
  get joints() { return fresh(this.target)?.joints ?? null; }
}
