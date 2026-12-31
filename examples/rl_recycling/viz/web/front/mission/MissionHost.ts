import type { CellPath, MapMarkers, Marker, Place, Zone } from './markers.ts';

export interface Reply { ok: boolean; error?: { message?: string } }
/** markers/upsert 가 받는 것: 나머지 칸은 노드가 채운다 */
export type NewMarker = Pick<Marker, 'name' | 'kind' | 'pose' | 'scale' | 'properties'>;
export type NewZone = Pick<Zone, 'name' | 'kind' | 'shape' | 'pose' | 'size' | 'properties'> & Partial<Pick<Zone, 'polygon'>>;
/** what a skill is started with */
export type Goal = { skill: string } & Record<string, unknown>;

export type MissionHost = {
  onTopic(name: 'map_markers', callback: (message: MapMarkers | null) => void): () => void;
  onTopic(name: 'skills/status', callback: (message: SrfViz.Messages[2]) => void, options: SrfViz.TopicOptions): () => void;
  latest(name: 'map'): SrfViz.Messages[8] | undefined;
  latest(name: 'plan'): SrfViz.Messages[9] | undefined;
  rpc(method: 'markers/save', params: object): Promise<{ ok: boolean }>;
  rpc(method: 'markers/upsert', params: { markers?: NewMarker[]; zones?: NewZone[] }): Promise<Reply>;
  rpc(method: 'markers/remove', params: { names: string[] }): Promise<Reply>;
  rpc(method: 'nav_cell/plan' | 'nav_cell/goto', params: Place | { poses: Place[] }): Promise<CellPath>;
  rpc(method: 'nav_cell/preview', params: { poses: Place[] } | { start: Place; goal: Place }): Promise<CellPath>;
  rpc(method: 'recycle/start', params: Goal): Promise<{ accepted: boolean; error?: string }>;
  rpc(method: 'recycle/stop', params: object): Promise<{ success: boolean; message?: string }>;
  rpc(method: 'skills/stop', params: { skill: string }): Promise<{ ok: boolean; message?: string }>;
} & SrfViz.Host;
/** the line under the buttons */
export type Tell = (text: SrfViz.Said, level?: string) => void;
