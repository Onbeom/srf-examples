type Answer = Promise<{ error?: string }>;

export type PhoneTeleopHost = {
  onTopic(name: 'diagnostics', callback: (message: SrfViz.Messages[10]) => void): () => void;
  onTopic(name: `${string}/target_joint_states`, callback: (message: SrfViz.Messages[7]) => void): () => void;
  latest(name: 'joint_states'): SrfViz.Messages[7] | undefined;
  onTopic(name: `${string}/target_pose`, callback: (message: SrfViz.Messages[12]) => void): () => void;
  onTopic(name: `${string}/imu/data`, callback: (message: SrfViz.Messages[5]) => void): () => void;
  rpc(method: 'teleop/start' | 'teleop/stop'): Answer;
} & SrfViz.Host;
