export const DEG = 180 / Math.PI;
export const NAMES = ['joint1', 'joint2', 'joint3', 'joint4', 'gripper_left_joint'];
export const MOTORS = ['joint1', 'joint2', 'joint3', 'joint4', 'gripper'];
export const GRIPPER = 4;
export const RANGES = [[-180, 180], [-180, 180], [-180, 180], [-102.6, 117], [0, 27]];  // 도, 그리퍼는 mm. mission_policy.hpp kArmLower/Upper 와 같다 — joint4 만 원래 한계 (그리퍼가 팔뚝에 닿는다, 사용자 2026-12-11)

/** rad (the gripper m) and the current of the motor (A, opencr_control), as the robot said them: undefined or not a number = it did not */
export interface Joint { value: number; amps?: number }

/** the five joints in the order of NAMES, null = no such message */
export function jointsOf(message: SrfViz.Messages[7]): Joint[] | null {
  if (!message || !Array.isArray(message.names) || !Array.isArray(message.positions)) return null;
  return NAMES.map((name) => {
    const at = message.names.lastIndexOf(name);
    return { value: message.positions[at], amps: message.efforts?.[at] };
  });
}
export const gripMmOf = (joints: Joint[]) => (Number.isFinite(joints[GRIPPER].value) ? (joints[GRIPPER].value * 1000).toFixed(1) : '-');
