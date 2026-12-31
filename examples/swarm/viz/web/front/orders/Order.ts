export interface Scene { points: number[][]; colors?: number[][]; hold?: number }
/** swarm/order · swarm/check */
export interface Order { id: string; units: string[]; scenes?: Scene[]; loop?: boolean; keep?: boolean; speed?: number; freeze?: boolean }
/** swarm/plans: what a leader flies now */
export interface Flight { id: string; units: string[]; scenes: Scene[]; start: number; waiting?: unknown; paused?: number; freeze?: boolean }
