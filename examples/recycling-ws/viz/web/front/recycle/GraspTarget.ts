export type GraspHost = { latest(name: 'sim_graspable'): SrfViz.Messages[9] | undefined } & SrfViz.Host;

/** 시뮬레이터가 알려 주는 집을 물체 (sim_graspable) 를 3D 에 표시 */
export class GraspTarget implements SrfViz.Overlay {
  readonly order3d = 25;

  constructor(private readonly host: GraspHost) {}

  draw3d(context: CanvasRenderingContext2D, { project3d }: SrfViz.View3d) {
    const { host } = this;
    const path = host.latest('sim_graspable');
    if (!path?.poses?.length) return;
    const pose = path.poses[0].pose;
    if (!pose || !pose.position) return;
    const frame = host.frameTransform(path.header.frame);
    if (!frame) return;
    const c = Math.cos(frame.yaw);
    const s = Math.sin(frame.yaw);
    const wx = frame.x + c * pose.position.x - s * pose.position.y;
    const wy = frame.y + s * pose.position.x + c * pose.position.y;
    const wz = pose.position.z;
    const center = project3d(wx, wy, Math.max(0.008, wz));
    if (!center) return;
    const ring: { x: number; y: number }[] = [];
    const r = 0.028;
    for (let i = 0; i <= 24; ++i) {
      const a = (i / 24) * Math.PI * 2;
      const p = project3d(wx + Math.cos(a) * r, wy + Math.sin(a) * r,
                          Math.max(0.008, wz));
      if (!p) return;
      ring.push(p);
    }
    context.beginPath();
    context.moveTo(ring[0].x, ring[0].y);
    for (const p of ring.slice(1)) context.lineTo(p.x, p.y);
    context.closePath();
    context.fillStyle = 'rgba(255, 220, 90, 0.18)';
    context.fill();
    context.strokeStyle = 'rgba(255, 220, 90, 0.95)';
    context.lineWidth = 2;
    context.stroke();
    const base = project3d(wx, wy, 0.008);
    if (base) {
      context.strokeStyle = 'rgba(255, 220, 90, 0.55)';
      context.lineWidth = 1;
      context.beginPath();
      context.moveTo(base.x, base.y);
      context.lineTo(center.x, center.y);
      context.stroke();
    }
    context.fillStyle = '#ffe178';
    context.beginPath();
    context.arc(center.x, center.y, 3, 0, Math.PI * 2);
    context.fill();
    context.fillStyle = '#ffe178';
    context.font = '11px system-ui';
    context.fillText('grasp', center.x + 6, center.y - 6);
  }
}
