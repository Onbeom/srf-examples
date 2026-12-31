/** recycle/status. waiting: 상자 같은 것이 앞을 막아 비키기를 기다린다 (치우지 않는다) */
export interface RecycleStatus { state: string; command?: string; phase?: string; target?: string; detail?: string; waiting?: boolean; waiting_reason?: string }
/** the settings files of the mission (configs/policy/mission/*.yaml), and the one the robot starts with */
export interface Policies { policies: { name: string }[]; default: string }
export type RecycleHost = {
  subscribe(name: 'recycle/status', callback: (message: SrfViz.Messages[2], origin: string) => void, options?: SrfViz.TopicOptions): () => void;
  callService(name: 'recycle/start', request: { text: string }): Promise<{ accepted: boolean; error?: string }>;
  callService(name: 'recycle/stop', request: object): Promise<{ success: boolean; message?: string }>;
  callService(name: 'recycle/policies', request: object): Promise<Partial<Policies>>;
  setTarget(origin: string, on: boolean): void;
} & SrfViz.Host;