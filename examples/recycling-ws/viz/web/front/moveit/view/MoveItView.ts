// <recycling-ws-moveit-view>: the MoveIt tab. The arm, the target and the plan on a canvas, and the drag of the target
import { elementDefine, onConnectedAfter, onConnectedBody, query } from '@dooboostore/simple-web-component';
import { tr } from 'srf-viz/i18n';
import type { Goals } from '../Goals.ts';
import type { MoveIt } from '../MoveIt.ts';
import type { MoveItHost } from '../MoveItHost.ts';
import type { Target } from '../Target.ts';
import { Camera } from './Camera.ts';
import type { Point } from './geometry.ts';
import { PlanDrawing } from './PlanDrawing.ts';
import { RobotDrawing } from './RobotDrawing.ts';
import { TargetDrag } from './TargetDrag.ts';
import { TargetDrawing } from './TargetDrawing.ts';
import { Workspace } from './Workspace.ts';

export interface MoveItView extends HTMLElement {
  host: MoveItHost;
  target: Target;
  goals: Goals;
  /** its switch of the reachable space */
  panel: Pick<MoveIt, 'workspace'>;
  /** joint1: workspace 평면과 target yaw를 IK와 같은 기준으로 맞춘다 */
  armOrigin: Point;
  /** draws all the time, until pause() */
  run(): void;
  pause(): void;
}

export default (w: SrfViz.Host['window']) => {
  const tagName = 'recycling-ws-moveit-view';
  if (w.customElements.get(tagName)) return tagName;

  @elementDefine(tagName, { window: w })
  class MoveItViewImpl extends w.HTMLElement implements MoveItView {
    host!: MoveItHost;
    target!: Target;
    goals!: Goals;
    panel!: MoveItView['panel'];
    armOrigin!: Point;
    @query('canvas') private canvas!: HTMLCanvasElement;
    private context: CanvasRenderingContext2D | null = null;
    private readonly camera = new Camera();
    private workspace!: Workspace;
    private plan!: PlanDrawing;
    private robot!: RobotDrawing;
    private goal!: TargetDrawing;
    private frame = 0;

    @onConnectedBody
    render() { return '<style>recycling-ws-moveit-view { display: contents; } recycling-ws-moveit-view canvas { width: 100%; height: 100%; display: block; cursor: crosshair; }</style><canvas></canvas>'; }

    @onConnectedAfter
    start() {
      const { canvas, camera, host, target, armOrigin } = this, context = this.context = canvas.getContext('2d')!;
      this.workspace = new Workspace(host, target, armOrigin);
      this.plan = new PlanDrawing(host, context, camera);
      this.robot = new RobotDrawing(host, context, camera);
      this.goal = new TargetDrawing(host, context, camera, target, armOrigin);
      new TargetDrag(canvas, camera, target, this.goals, this.goal);
    }

    run() {
      this.frame = w.requestAnimationFrame(() => this.run());
      try {
        if (this.context) this.draw(this.context);
      } catch (error) {
        console.error('moveit draw', error);
      }
    }

    pause() { w.cancelAnimationFrame(this.frame); }

    private draw(context: CanvasRenderingContext2D) {
      const { canvas, camera } = this, ratio = w.devicePixelRatio || 1, width = canvas.clientWidth, height = canvas.clientHeight;
      if (width <= 0 || height <= 0) return;
      if (canvas.width !== Math.floor(width * ratio) || canvas.height !== Math.floor(height * ratio)) {
        canvas.width = Math.floor(width * ratio);
        canvas.height = Math.floor(height * ratio);
      }
      camera.width = width;
      camera.height = height;
      context.setTransform(ratio, 0, 0, ratio, 0, 0);
      context.clearRect(0, 0, width, height);
      context.fillStyle = '#5f7188';
      context.font = '12px system-ui';
      context.fillText(tr('recycling-ws.moveit.drag_the_tcp_shift_z_ctrl_horizontal_pitch_down_ctrl_vertica'), 12, height - 12);
      this.drawFloor(context);
      this.plan.draw();
      if (this.panel.workspace) this.workspace.draw(context, camera);
      this.robot.draw();
      this.goal.draw();
    }

    private drawFloor(context: CanvasRenderingContext2D) {
      const { project } = this.camera;
      context.strokeStyle = '#141c27';
      context.lineWidth = 1;
      for (let i = -1; i <= 4; ++i) {
        const a = project({ x: i * 0.1, y: -0.3, z: 0 });
        const b = project({ x: i * 0.1, y: 0.3, z: 0 });
        const c = project({ x: -0.1, y: i * 0.1, z: 0 });
        const d = project({ x: 0.4, y: i * 0.1, z: 0 });
        if (a && b) { context.beginPath(); context.moveTo(a.x, a.y); context.lineTo(b.x, b.y); context.stroke(); }
        if (c && d) { context.beginPath(); context.moveTo(c.x, c.y); context.lineTo(d.x, d.y); context.stroke(); }
      }
    }
  }

  return tagName;
};
