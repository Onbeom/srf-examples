import type { VlaHost } from '../vla/VlaRows.ts';
import type { GraspHost } from './GraspTarget.ts';
import type { Policies } from './Recycle.ts';

export type RecycleHost = {
  subscribe(name: 'recycle/status', callback: (message: SrfViz.Messages[2]) => void): () => void;
  callService(name: 'recycle/start', request: { text: string }): Promise<{ accepted: boolean; error?: string }>;
  callService(name: 'recycle/stop', request: object): Promise<{ success: boolean; message?: string }>;
  callService(name: 'recycle/policies', request: object): Promise<Partial<Policies>>;
} & VlaHost & GraspHost;