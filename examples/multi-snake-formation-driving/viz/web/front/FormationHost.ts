import type { LabMap, Reply, Status } from './types.ts';

export type FormationHost = {
  callService(name: 'formation/map', request: object): Promise<LabMap>;
  callService(name: 'formation/status', request: object): Promise<Status>;
  callService(name: string, request: object, options?: SrfViz.CallOptions): Promise<Reply>;
  subscribe(name: `${string}/costmap`, callback: (message: SrfViz.Grid, origin: string) => void, options?: SrfViz.TopicOptions): () => void;
} & SrfViz.Host;
