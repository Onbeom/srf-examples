import type { VlaHost } from '../vla/VlaRows.ts';
import type { GraspHost } from './GraspTarget.ts';
import type { Policies } from './Recycle.ts';
import type { RecycleActionHost } from './RecycleAction.ts';

export type RecycleHost = {
  subscribe(name: 'recycle/status', callback: (message: SrfViz.Messages[2]) => void): () => void;
  callService(name: 'recycle/policies', request: object): Promise<Partial<Policies>>;
} & VlaHost & GraspHost & RecycleActionHost;
