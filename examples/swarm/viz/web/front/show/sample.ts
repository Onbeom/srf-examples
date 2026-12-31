import { H, W } from './size.ts';

// 칠한 화소를 n 개의 고른 점으로: 서로 멀리 (가장 먼 화소부터) 고른 뒤, 가까운 화소들의 가운데로 몇 번 옮긴다 (Lloyd)
export function sample(canvas: HTMLCanvasElement, n: number) {
  const { data } = canvas.getContext('2d')!.getImageData(0, 0, W, H), ink: number[][] = [];
  for (let y = 0; y < H; y += 2) for (let x = 0; x < W; x += 2) { const i = 4 * (y * W + x); if (data[i + 3] > 100 && data[i] + data[i + 1] + data[i + 2] > 90) ink.push([x, y, data[i], data[i + 1], data[i + 2]]); }
  if (ink.length < n) return null;
  const far = new Float32Array(ink.length).fill(1e9), chosen = [ink[0].slice()];
  while (chosen.length < n) {
    const last = chosen[chosen.length - 1];
    let best = 0;
    ink.forEach((p, i) => { far[i] = Math.min(far[i], (p[0] - last[0]) ** 2 + (p[1] - last[1]) ** 2); if (far[i] > far[best]) best = i; });
    chosen.push(ink[best].slice());
  }
  for (let round = 0; round < 12; round++) {
    const sum = chosen.map(() => [0, 0, 0]);
    for (const p of ink) { let best = 0, d = 1e9; chosen.forEach((q, i) => { const e = (p[0] - q[0]) ** 2 + (p[1] - q[1]) ** 2; if (e < d) d = e, best = i; }); const s = sum[best]; s[0] += p[0]; s[1] += p[1]; s[2]++; }
    chosen.forEach((q, i) => { if (sum[i][2]) q[0] = sum[i][0] / sum[i][2], q[1] = sum[i][1] / sum[i][2]; });
  }
  let near = 1e9;
  for (let i = 0; i < n; i++) for (let j = 0; j < i; j++) near = Math.min(near, Math.hypot(chosen[i][0] - chosen[j][0], chosen[i][1] - chosen[j][1]));
  if (!(near > .5)) return null;
  return {
    size: near,  // 화소: 가장 가까운 두 점
    points: chosen.map(([x, y]) => [x - W / 2, H / 2 - y]),
    colors: chosen.map(([x, y]) => { const p = ink.reduce((a, b) => ((b[0] - x) ** 2 + (b[1] - y) ** 2 < (a[0] - x) ** 2 + (a[1] - y) ** 2 ? b : a)); return [p[2] / 255, p[3] / 255, p[4] / 255]; }),
  };
}
