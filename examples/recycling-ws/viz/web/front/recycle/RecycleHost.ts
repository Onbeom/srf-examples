import type { VlaHost } from '../vla/VlaRows.ts';
import type { GraspHost } from './GraspTarget.ts';
import type { Policies } from './Recycle.ts';

export type RecycleHost = {
  onTopic(name: 'recycle/status', callback: (message: SrfViz.Messages[2]) => void): () => void;
  rpc(method: 'recycle/start', params: { text: string }): Promise<{ accepted: boolean; error?: string }>;
  rpc(method: 'recycle/stop', params: object): Promise<{ success: boolean; message?: string }>;
  rpc(method: 'recycle/policies', params: object): Promise<Partial<Policies>>;
} & VlaHost & GraspHost;
