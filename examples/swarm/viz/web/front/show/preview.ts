import type { Order, Scene } from '../orders/Order.ts';

/** swarm/preview */
export interface Preview {
  id: string;
  refused?: string;
  step: number;
  duration: number;
  legs: { scene: number; depart: number; arrive: number; leave: number }[];
  tracks: number[][];
  nearest: number[];
  fastest: number[];
}
/** 그리고 거기서 셈한 것 */
export interface Seen extends Preview { colors: number[][][]; near: number; fast: number; out: number }
/** 마지막으로 점검시킨 것 */
export interface Plan { id: string; order: Order & { scenes: Scene[] }; from: number[][]; refused: SrfViz.Said; seen?: Seen; moved?: boolean }
