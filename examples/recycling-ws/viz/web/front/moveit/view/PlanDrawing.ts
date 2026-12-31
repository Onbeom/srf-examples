import type { MoveItHost } from '../MoveItHost.ts';
import type { Camera } from './Camera.ts';

/** What MoveIt planned: the way of the tip and the arm at the point the slider shows */
export class PlanDrawing {
  private readonly project: Camera['project'];

  constructor(private readonly host: MoveItHost, private readonly context: CanvasRenderingContext2D, camera: Camera) { this.project = camera.project; }

  draw() {
    const { host, context, project } = this;
    // 계획된 TCP 궤적 (Qt Viz와 동일한 moveit_path).
    const path = host.latest('moveit_path');
    if (path && path.poses?.length > 1) {
      context.strokeStyle = 'rgba(95, 211, 160, 0.9)';
      context.lineWidth = 2;
      context.beginPath();
      let started = false;
      for (const stamped of path.poses) {
        const point = project(stamped.pose.position);
        if (!point) {
          started = false;
          continue;
        }
        if (started) context.lineTo(point.x, point.y);
        else { context.moveTo(point.x, point.y); started = true; }
      }
      context.stroke();
      const end = project(path.poses[path.poses.length - 1].pose.position);
      if (end) {
        context.fillStyle = '#5fd3a0';
        context.beginPath(); context.arc(end.x, end.y, 3.5, 0, Math.PI * 2); context.fill();
      }
    }

    // 미리보기/스크럽 자세의 링크 체인 (계획 시점의 moveit_arm).
    const previewArm = host.latest('moveit_arm');
    if (previewArm && previewArm.poses?.length > 1) {
      const points = previewArm.poses.map((stamped) => project(stamped.pose.position))
          .filter((point) => point !== null);
      if (points.length > 1) {
        context.strokeStyle = '#6aa9ff';
        context.lineWidth = 1.5;
        context.setLineDash([4, 3]);
        context.beginPath();
        context.moveTo(points[0].x, points[0].y);
        for (let i = 1; i < points.length; ++i) context.lineTo(points[i].x, points[i].y);
        context.stroke();
        context.setLineDash([]);
      }
    }
  }
}
