import type { MoveItHost } from '../MoveItHost.ts';
import type { Target } from '../Target.ts';
import type { Camera, Projected } from './Camera.ts';
import { all, matrixOf, rotationOf, yawFrom, type Orientation, type Point } from './geometry.ts';

const RING = 0.042;  // m
type ToWorld = (local: number[]) => Point;

/** The target of the arm as a disc with three axes, and the tip where it is now */
export class TargetDrawing {
  /** where the target is on the screen, null = not drawn */
  private at: Projected | null = null;

  constructor(private readonly host: MoveItHost, private readonly context: CanvasRenderingContext2D, private readonly camera: Camera, private readonly target: Target, private readonly armOrigin: Point) {}

  isAt(x: number, y: number) { return this.at !== null && Math.hypot(x - this.at.x, y - this.at.y) <= 34; }

  /** the target the robot has, '' = none */
  serverKey() {
    const target = this.host.latest('moveit_target_pose');
    if (!target || !target.pose || !target.pose.position || !target.pose.orientation) return '';
    const p = target.pose.position;
    const q = target.pose.orientation;
    return [p.x, p.y, p.z, q.x, q.y, q.z, q.w].map((value) => Number(value).toFixed(5)).join(',');
  }

  draw() {
    const { host, target, context } = this, server = host.latest('moveit_target_pose');
    this.at = null;
    // 드래그 중에는 네트워크 왕복을 기다리지 않고 입력값으로 즉시 그린다.
    // 드래그가 끝난 뒤에도 서버가 새 target을 발행할 때까지 로컬 값을 유지한다.
    // (preview가 늦거나 IK 실패일 때 옛 위치로 순간적으로 튀는 것을 막는다.)
    if (target.hold && this.serverKey() !== target.holdKey) target.hold = false;
    // 현재 TCP는 하드코딩 체인이 아니라 URDF end_effector_link의 FK를 쓴다.
    // moveit_arm/preview와 같은 링크 기준이라 카메라 회전 중에도 마커가 붙어 있다.
    const [tipX, tipY, tipZ] = host.urdfLinkFrames().find((frame) => frame.name === 'end_effector_link')?.point ?? [];
    const currentTcp = tipX === undefined ? null : { x: tipX, y: tipY, z: tipZ };
    let pose: Point | null = server ? server.pose.position : null;
    let orientation: Orientation | null = server ? server.pose.orientation : null;
    if (target.follow && currentTcp) {
      // 뷰에 처음 들어왔을 때는 서버에 남아 있는 옛 moveit_target_pose가 아니라
      // 지금 팔끝(TCP)에 목표 원반을 둔다.
      pose = currentTcp;
    } else if (!pose && currentTcp) {
      pose = currentTcp;
      orientation = { x: 0, y: 0, z: 0, w: 1 };
    }
    const edited = target.dragging || target.hold || performance.now() - target.at < 250, { values } = target;
    if (edited && !target.follow) pose = { x: Number(values.x), y: Number(values.y), z: Number(values.z) };
    if (pose && Number.isFinite(pose.x) && Number.isFinite(pose.y) && Number.isFinite(pose.z)) {
      const yaw = yawFrom(this.armOrigin, pose.x, pose.y);
      // 드래그/입력 중에는 로컬 pitch로 즉시 회전한다 (응답 대기 없음).
      this.drawTarget(pose, target.follow ? rotationOf(yaw, target.pitch) : edited ? rotationOf(yaw, Number(values.pitch) || 0) : matrixOf(orientation));
    }
    const tcp = currentTcp && this.camera.project(currentTcp);
    if (!tcp) return;
    context.fillStyle = '#ffb36b';
    context.beginPath(); context.arc(tcp.x, tcp.y, 6, 0, Math.PI * 2); context.fill();
  }

  // Qt Viz처럼 목표 자세 평면에 놓인 동그란 판(링) + 3축으로 그린다.
  private drawTarget(pose: Point, r: number[][]) {
    const { context, camera: { project } } = this, point = project(pose);
    if (!point) return;
    this.at = point;
    const { x: px, y: py, z: pz } = pose;
    const toWorld: ToWorld = (local) => ({
      x: px + r[0][0] * local[0] + r[0][1] * local[1] + r[0][2] * local[2],
      y: py + r[1][0] * local[0] + r[1][1] * local[1] + r[1][2] * local[2],
      z: pz + r[2][0] * local[0] + r[2][1] * local[1] + r[2][2] * local[2],
    });
    this.disc(toWorld, RING, 'rgba(255, 220, 90, 0.16)', 'rgba(255, 220, 90, 0.85)', 1.8);
    // 자세가 카메라를 향해 링이 edge-on이 되면 원이 선으로 보인다.
    // 화면 기준 원을 항상 같이 그려서 목표 위치/드래그 핸들을 보이게 한다.
    context.beginPath();
    context.arc(point.x, point.y, 15, 0, Math.PI * 2);
    context.fillStyle = 'rgba(255, 220, 90, 0.12)';
    context.fill();
    context.strokeStyle = 'rgba(255, 220, 90, 0.9)';
    context.lineWidth = 1.8;
    context.stroke();
    const axes: [Point, string][] = [
      [toWorld([0.055, 0, 0]), '#ff6b6b'],
      [toWorld([0, 0.055, 0]), '#54d18c'],
      [toWorld([0, 0, 0.055]), '#6aa9ff'],
    ];
    context.lineWidth = 1.6;
    for (const [end, color] of axes) {
      const projected = project(end);
      if (!projected) continue;
      context.strokeStyle = color;
      context.beginPath(); context.moveTo(point.x, point.y); context.lineTo(projected.x, projected.y);
      context.stroke();
    }
    context.strokeStyle = '#ffdc5a';
    context.lineWidth = 1.6;
    context.beginPath(); context.moveTo(point.x - 6, point.y); context.lineTo(point.x + 6, point.y);
    context.moveTo(point.x, point.y - 6); context.lineTo(point.x, point.y + 6); context.stroke();

    // 목표 그리퍼 크기: TCP 링 안의 작은 원이 grip(0~27mm)에 비례해 차오른다.
    // 0mm=작은 점, 27mm=바깥 링을 거의 꽉 채움. 방향/자세와 무관하게 크기만 보여준다.
    const gripMm = Math.max(0, Number(this.target.values.grip) || 0);
    this.disc(toWorld, 0.004 + (RING - 0.004) * Math.min(1, gripMm / 27), 'rgba(255, 179, 107, 0.32)', '#ffb36b', 1.5);
    const labelX = point.x + 14 + 76 < this.camera.width ? point.x + 14 : point.x - 90;
    this.label(`grip ${gripMm.toFixed(1)} mm`, '10px system-ui', '#ffb36b', labelX, point.y + 18);
    this.label('TCP target', '11px system-ui', '#ffe178', labelX, point.y - 10);
  }

  private disc(toWorld: ToWorld, radius: number, fill: string, stroke: string, lineWidth: number) {
    const { context } = this, ring: (Projected | null)[] = [];
    for (let i = 0; i <= 32; ++i) {
      const angle = (i / 32) * Math.PI * 2;
      ring.push(this.camera.project(toWorld([radius * Math.cos(angle), radius * Math.sin(angle), 0])));
    }
    if (!all(ring)) return;
    context.beginPath();
    context.moveTo(ring[0].x, ring[0].y);
    for (const item of ring.slice(1)) context.lineTo(item.x, item.y);
    context.closePath();
    context.fillStyle = fill;
    context.fill();
    context.strokeStyle = stroke;
    context.lineWidth = lineWidth;
    context.stroke();
  }

  private label(text: string, font: string, color: string, x: number, y: number) {
    const { context } = this;
    context.font = font;
    context.lineWidth = 3;
    context.strokeStyle = 'rgba(0, 0, 0, 0.72)';
    context.strokeText(text, x, y);
    context.fillStyle = color;
    context.fillText(text, x, y);
  }
}
