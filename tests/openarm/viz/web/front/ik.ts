// Which joint angles bring the TCP to a pose: damped least squares from where the joints are, inside their limits. No DOM (tests/test_ik.mjs)
export type Matrix = readonly (readonly number[])[];
/** where the TCP is, and of each joint a point on its axis and the direction of it, for these angles */
export type Forward = (q: readonly number[]) => { tip: Matrix; joints: { point: readonly number[]; axis: readonly number[] }[] };
export interface Limit { lower: number; upper: number }
export interface Solution { q: number[]; reached: boolean }

const NEAR_M = 0.002, NEAR_RAD = 0.01;
const ARM_M = 0.3;       // a radian of the hand counts as this many metres
const DAMPING = 0.02, STEP_RAD = 0.25, STEPS = 120, PATIENCE = 10;  // steps without getting a hundredth nearer

const cross = (a: readonly number[], b: readonly number[]) => [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]];
const clamp = (value: number, { lower, upper }: Limit) => Math.max(lower, Math.min(upper, value));

/** the turn from one orientation to the other, as axis × angle */
function turn(from: Matrix, to: Matrix): number[] {
  const r = [0, 1, 2].map((i) => [0, 1, 2].map((j) => [0, 1, 2].reduce((sum, k) => sum + to[i][k] * from[j][k], 0)));
  const v = [r[2][1] - r[1][2], r[0][2] - r[2][0], r[1][0] - r[0][1]], sin = Math.hypot(...v) / 2, cos = (r[0][0] + r[1][1] + r[2][2] - 1) / 2;
  const angle = Math.atan2(sin, cos);
  if (sin > 1e-6) return v.map((value) => value / (2 * sin) * angle);
  if (cos > 0) return [0, 0, 0];
  const most = [0, 1, 2].reduce((best, i) => (r[i][i] > r[best][best] ? i : best), 0);  // half a turn: the axis is a column of r + 1
  const axis = [0, 1, 2].map((i) => r[i][most] + (i === most ? 1 : 0)), length = Math.hypot(...axis);
  return axis.map((value) => value / length * Math.PI);
}

/** a x = b, a square (symmetric and positive here) */
function linear(a: number[][], b: number[]): number[] {
  const m = a.map((row, i) => [...row, b[i]]), n = b.length;
  for (let i = 0; i < n; ++i) {
    let pivot = i;
    for (let r = i + 1; r < n; ++r) if (Math.abs(m[r][i]) > Math.abs(m[pivot][i])) pivot = r;
    [m[i], m[pivot]] = [m[pivot], m[i]];
    for (let r = 0; r < n; ++r) {
      if (r === i) continue;
      const f = m[r][i] / m[i][i];
      for (let c = i; c <= n; ++c) m[r][c] -= f * m[i][c];
    }
  }
  return m.map((row, i) => row[n] / row[i]);
}

function from(forward: Forward, start: readonly number[], limits: readonly Limit[], target: Matrix): Solution & { error: number } {
  let q = start.map((value, i) => clamp(value, limits[i])), best = { q, reached: false, error: Infinity }, last = { step: 0, error: Infinity };
  for (let step = 0; step < STEPS; ++step) {
    const { tip, joints } = forward(q);
    const away = [0, 1, 2].map((k) => target[k][3] - tip[k][3]), spin = turn(tip, target);
    const error = Math.hypot(...away, ...spin.map((value) => value * ARM_M));
    if (error < best.error) best = { q, reached: false, error };
    if (error < last.error * 0.99) last = { step, error };
    else if (step - last.step >= PATIENCE) break;
    if (Math.hypot(...away) < NEAR_M && Math.hypot(...spin) < NEAR_RAD) return { q, reached: true, error };
    const e = [...away, ...spin.map((value) => value * ARM_M)];
    const columns = joints.map(({ point, axis }) => [...cross(axis, [0, 1, 2].map((k) => tip[k][3] - point[k])), ...axis.map((value) => value * ARM_M)]);
    const held = new Set<number>();  // joints at a limit that would go on outward
    let move: number[] = [];
    for (;;) {
      const free = columns.map((column, i) => (held.has(i) ? column.map(() => 0) : column));
      const square = e.map((_, r) => e.map((__, c) => free.reduce((sum, column) => sum + column[r] * column[c], r === c ? DAMPING ** 2 : 0)));
      const y = linear(square, e);
      move = free.map((column) => column.reduce((sum, value, k) => sum + value * y[k], 0));
      const more = move.findIndex((value, i) => !held.has(i) && ((value > 1e-9 && q[i] >= limits[i].upper) || (value < -1e-9 && q[i] <= limits[i].lower)));
      if (more < 0) break;
      held.add(more);
    }
    const scale = Math.min(1, STEP_RAD / Math.max(...move.map(Math.abs), 1e-9));
    q = q.map((value, i) => clamp(value + move[i] * scale, limits[i]));
  }
  return best;
}

/** from where the joints are; when that gets stuck (a straight arm cannot see how to bend), from bent ones. The nearest try when none gets there */
export function solve(forward: Forward, start: readonly number[], limits: readonly Limit[], target: Matrix): Solution {
  let best = from(forward, start, limits, target);
  for (let i = 0; i < start.length && !best.reached; ++i) {
    for (const bend of [0.6, -0.6]) {
      const next = from(forward, start.map((value, k) => (k === i ? value + bend : value)), limits, target);
      if (next.error < best.error || next.reached) best = next;
      if (best.reached) break;
    }
  }
  return best;
}
