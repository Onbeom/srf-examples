type Answer = Promise<{ error?: string }>;

export type PhoneTeleopHost = {
  subscribe(name: 'diagnostics', callback: (message: SrfViz.Messages[10]) => void): () => void;
  subscribe(name: `${string}/target_joint_states`, callback: (message: SrfViz.Messages[7]) => void): () => void;
  latest(name: 'joint_states'): SrfViz.Messages[7] | undefined;
  subscribe(name: `${string}/target_pose`, callback: (message: SrfViz.Messages[12]) => void): () => void;
  subscribe(name: `${string}/imu/data`, callback: (message: SrfViz.Messages[5]) => void): () => void;
  callService(name: 'teleop/start' | 'teleop/stop'): Answer;
} & SrfViz.Host;
