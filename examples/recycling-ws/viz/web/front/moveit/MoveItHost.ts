type Point = { x: number; y: number; z: number };
export type Progress = { state?: string; progress?: number };
export const progressText = ({ state, progress }: Progress) => `${state || '-'} ${Math.round((progress || 0) * 100)}%`;

export type MoveItHost = {
  subscribe(name: 'moveit_status' | 'moveit_state' | 'moveit/planner_list' | 'moveit/controller_list', callback: (message: SrfViz.Messages[2]) => void): () => void;
  latest(name: 'moveit_state'): SrfViz.Messages[2] | undefined;
  latest(name: 'moveit_path' | 'moveit_arm'): SrfViz.Messages[9] | undefined;
  latest(name: 'moveit_target_pose'): SrfViz.Messages[12] | undefined;
  sendGoal(action: 'moveit/send_goal', goal: Record<string, unknown>, options: SrfViz.GoalOptions<Progress>): Promise<SrfViz.Goal>;
  cancelGoal(action: 'moveit/cancel', params: { goal_id: string }): Promise<{ ok: boolean }>;
  callService(name: 'moveit/scrub', request: { index: number }): Promise<unknown>;
  setArmTorque(on: boolean): unknown;
  /** joint1 회전축의 base_link 좌표 */
  urdfArmOrigin(): Point;
  /** where the tip gets with this pitch */
  urdfWorkspace(pitch: number, q1: number, steps: number): number[][];
} & SrfViz.Host;
