export const far = (a: number[], b: number[]) => Math.hypot(a[0] - b[0], a[1] - b[1], a[2] - b[2]);
export const round = (p: number[]) => p.map((v) => Math.round(v * 1000) / 1000);
/** 가장 가까운 두 점의 사이 */
export const near = (points: number[][]) => { let d = 1e9; for (let i = 0; i < points.length; i++) for (let j = 0; j < i; j++) d = Math.min(d, far(points[i], points[j])); return d; };
/** 가운데 c 의 네모 */
export const block = (n: number, c: number[]) => { const side = Math.ceil(Math.sqrt(n)); return Array.from({ length: n }, (_, i) => round([c[0] + (i % side - (side - 1) / 2) * .9, c[1] + (Math.floor(i / side) - (Math.ceil(n / side) - 1) / 2) * .9, Math.max(1, c[2])])); };
/** a 에서 b 까지의 줄 위에 늘어세운다: 긴 만큼 넓게, 모자라면 뒤로 여러 줄 */
export const rank = (n: number, a: number[], b: number[], z: number) => {
  const long = Math.hypot(b[0] - a[0], b[1] - a[1]), across = Math.max(1, Math.min(n, Math.floor(long / .9) + 1)), gap = across > 1 ? long / (across - 1) : 0, u = [(b[0] - a[0]) / long, (b[1] - a[1]) / long];
  return Array.from({ length: n }, (_, i) => { const k = i % across, back = Math.floor(i / across) * .9; return round([a[0] + u[0] * k * gap + u[1] * back, a[1] + u[1] * k * gap - u[0] * back, z]); });
};
