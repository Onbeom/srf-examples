import type { Scene } from '../orders/Order.ts';
import { round } from '../orders/points.ts';
import type { Shot } from './Film.ts';
import { sample } from './sample.ts';

const SPACING = .75;  // m: 그림의 점 사이 (조장은 0.6 보다 가까운 것을 거절한다)
const FLOOR = 1.2;  // m

/** 그림 한 장 → 드론 n 대의 장면. middle 에, 남쪽 (관객) 에서 바로 보이게 세운다 */
export function sceneOf(one: Shot, n: number, middle: number[]): Scene | null {
  if (!(n in one.dots)) one.dots[n] = sample(one.image, n);
  const dots = one.dots[n];
  if (!dots) return null;
  const k = SPACING / dots.size, low = Math.min(...dots.points.map((p) => p[1])), c = middle.map((v) => Math.round(v));
  return { points: dots.points.map((p) => round([c[0] + p[0] * k, c[1], FLOOR + (p[1] - low) * k])), colors: dots.colors.map(round), hold: one.hold };
}
