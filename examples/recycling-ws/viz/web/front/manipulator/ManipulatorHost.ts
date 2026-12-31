import type { Progress } from '../moveit/MoveItHost.ts';

export type ManipulatorHost = {
  onTopic(name: 'joint_states', callback: (message: SrfViz.Messages[7]) => void): () => void;
  onTopic(name: 'arm_status' | 'skills/status', callback: (message: SrfViz.Messages[2]) => void, options?: SrfViz.TopicOptions): () => void;
  rpc(method: 'arm/set_torque_joints', params: { mask: string }): Promise<unknown>;
  sendGoal(action: 'moveit/send_goal', goal: { preset: string; plan_only: boolean; cartesian: boolean; grip: number }, options: SrfViz.GoalOptions<Progress>): Promise<SrfViz.Goal>;
  setArmTorque(on: boolean): unknown;
  /** 'all', or one motor */
  resetArm(motor: string): unknown;
  /** the arm and the mission: not the E-STOP, nothing is locked */
  stopArm(): unknown;
  beep(frequency: number, ms: number): unknown;
  sendJointState(topic: string, names: string[], positions: number[]): unknown;
} & SrfViz.Host;
