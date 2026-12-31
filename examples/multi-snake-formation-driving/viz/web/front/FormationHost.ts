import type { LabMap, Reply, Status } from './types.ts';

export type FormationHost = {
  rpc(method: 'formation/map', params: object): Promise<LabMap>;
  rpc(method: 'formation/status', params: object): Promise<Status>;
  rpc(method: string, params: object, timeoutMs?: number): Promise<Reply>;
  onTopic(name: `${string}/costmap`, callback: (message: SrfViz.Grid, origin: string) => void, options?: SrfViz.TopicOptions): () => void;
} & SrfViz.Host;
