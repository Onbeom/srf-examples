export type Point = { x: number; y: number; z: number };
export type Orientation = Point & { w: number };
/** three rows; the fourth number of a row is its translation */
export type Matrix = readonly (readonly number[])[];

/** no point of the list is behind the camera */
export const all = <T>(list: (T | null)[]): list is T[] => list.every(Boolean);

export function applyMatrix(matrix: Matrix, point: readonly number[]) {
  return [
    matrix[0][0] * point[0] + matrix[0][1] * point[1] + matrix[0][2] * point[2] + matrix[0][3],
    matrix[1][0] * point[0] + matrix[1][1] * point[1] + matrix[1][2] * point[2] + matrix[1][3],
    matrix[2][0] * point[0] + matrix[2][1] * point[1] + matrix[2][2] * point[2] + matrix[2][3],
  ];
}

export function matrixOf(quaternion: Orientation | null) {
  if (!quaternion || ![quaternion.x, quaternion.y, quaternion.z, quaternion.w].every(Number.isFinite)) {
    return [[1, 0, 0], [0, 1, 0], [0, 0, 1]];
  }
  const length = Math.hypot(quaternion.x, quaternion.y, quaternion.z, quaternion.w) || 1;
  const x = quaternion.x / length;
  const y = quaternion.y / length;
  const z = quaternion.z / length;
  const w = quaternion.w / length;
  return [
    [1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)],
    [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)],
    [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)],
  ];
}

/** where joint1 looks for the tip to be over this place */
export const yawFrom = (origin: Point, x: number, y: number) => Math.atan2(y - origin.y, x - origin.x);

// 로컬 입력값(위치/pitch)으로 목표 자세 행렬을 만든다.
// 드래그 중에는 서버 응답을 기다리지 않고 이 값으로 원반을 즉시 회전시킨다.
/** yaw: of the arm (joint1) towards the target */
export function rotationOf(yaw: number, pitchDegrees: number) {
  const pitch = pitchDegrees * Math.PI / 180.0;
  const cy = Math.cos(yaw);
  const sy = Math.sin(yaw);
  const cp = Math.cos(pitch);
  const sp = Math.sin(pitch);
  // Rz(yaw) * Ry(+pitch): pitch_down(+가 아래) 규약과 맞춘다.
  return [
    [cy * cp, -sy, cy * sp],
    [sy * cp, cy, sy * sp],
    [-sp, 0, cp],
  ];
}
