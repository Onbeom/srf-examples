import type { CellPath, MapMarkers, Marker, Place, Zone } from './markers.ts';

export interface Reply { ok: boolean; error?: { message?: string } }
/** markers/upsert 가 받는 것: 나머지 칸은 노드가 채운다 */
export type NewMarker = Pick<Marker, 'name' | 'kind' | 'pose' | 'scale' | 'properties'>;
export type NewZone = Pick<Zone, 'name' | 'kind' | 'shape' | 'pose' | 'size' | 'properties'> & Partial<Pick<Zone, 'polygon'>>;
/** what a skill is started with */
export type Goal = { skill: string } & Record<string, unknown>;

export type MissionHost = {
  subscribe(name: 'map_markers', callback: (message: MapMarkers | null) => void): () => void;
  subscribe(name: 'skills/status', callback: (message: SrfViz.Messages[2]) => void, options: SrfViz.TopicOptions): () => void;
  latest(name: 'map'): SrfViz.Messages[8] | undefined;
  latest(name: 'plan'): SrfViz.Messages[9] | undefined;
  callService(name: 'markers/save', request: object): Promise<{ ok: boolean }>;
  callService(name: 'markers/upsert', request: { markers?: NewMarker[]; zones?: NewZone[] }): Promise<Reply>;
  callService(name: 'markers/remove', request: { names: string[] }): Promise<Reply>;
  callService(name: 'nav_cell/plan' | 'nav_cell/goto', request: Place | { poses: Place[] }): Promise<CellPath>;
  callService(name: 'nav_cell/preview', request: { poses: Place[] } | { start: Place; goal: Place }): Promise<CellPath>;
  callService(name: 'recycle/start', request: Goal): Promise<{ accepted: boolean; error?: string }>;
  callService(name: 'recycle/stop', request: object): Promise<{ success: boolean; message?: string }>;
  callService(name: 'skills/stop', request: { skill: string }): Promise<{ ok: boolean; message?: string }>;
} & SrfViz.Host;
/** the line under the buttons */
export type Tell = (text: SrfViz.Said, level?: string) => void;