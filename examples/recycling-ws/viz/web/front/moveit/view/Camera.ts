import type { Point } from './geometry.ts';

export type Projected = { x: number; y: number; depth: number };
const clamp = (value: number, min: number, max: number) => Math.max(min, Math.min(max, value));

/** Where the MoveIt tab looks from */
export class Camera {
  /** of the canvas, px */
  width = 0;
  height = 0;
  private yaw = -0.6;
  private pitch = 0.45;
  private distance = 1.05;
  private readonly center: Point = { x: 0.15, y: 0.0, z: 0.18 };

  /** null: behind the camera */
  readonly project = (point: Point): Projected | null => {
    const { width, height, yaw, pitch, center } = this;
    const dx = (Number(point.x) || 0) - center.x;
    const dy = (Number(point.y) || 0) - center.y;
    const dz = (Number(point.z) || 0) - center.z;
    const cy = Math.cos(yaw);
    const sy = Math.sin(yaw);
    const rx = cy * dx + sy * dy;
    const ry = -sy * dx + cy * dy;
    const cp = Math.cos(pitch);
    const sp = Math.sin(pitch);
    const depth = ry * sp - dz * cp + this.distance;
    if (depth <= 0.05) return null;
    const scale = Math.min(width, height) * 0.92 / depth;
    return { x: width * 0.5 + rx * scale, y: height * 0.58 - (ry * cp + dz * sp) * scale, depth };
  };

  turn(dx: number, dy: number) {
    this.yaw -= dx * 0.008;
    this.pitch = clamp(this.pitch - dy * 0.008, 0.12, 1.25);
  }

  zoom(closer: boolean) { this.distance = clamp(this.distance * (closer ? 0.9 : 1.1), 0.35, 4.0); }

  // 화면에서 끈 방향 그대로 TCP가 따라오도록 현재 카메라 yaw/pitch 기준으로
  // 월드 XY를 계산한다. 카메라를 돌린 뒤에도 '보고 있는 화면' 기준으로 움직인다.
  /** a drag on the screen as a way in the world, step = m for a pixel */
  worldMove(dx: number, dy: number, step: number) {
    const cy = Math.cos(this.yaw);
    const sy = Math.sin(this.yaw);
    const cp = Math.cos(this.pitch);
    const right = dx * step;
    const down = (dy / Math.max(0.2, cp)) * step;
    return { x: cy * right + sy * down, y: sy * right - cy * down };
  }
}
