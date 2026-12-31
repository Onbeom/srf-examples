import { t } from 'srf-viz/i18n';
import { parseFields } from 'srf-viz/util';
import { Choice } from './Choice.ts';
import { progressText, type MoveItHost } from './MoveItHost.ts';
import type { Target } from './Target.ts';

type Point = { x: number; y: number; z: number };
const key = (name: string) => `recycling-ws.moveit.${name}`;

/** What MoveIt is asked: plan, execute, cancel, a pose by its name, a point of the planned path */
export class Goals {
  readonly planner = new Choice('srf_moveit/CartesianPlanner', 'srf_moveit/JointSpacePlanner');
  readonly controller = new Choice('srf_moveit/SimpleControllerManager');
  cartesian = true;
  private goal = '';
  private previewTimer = 0;
  private scrubTimer = 0;

  constructor(private readonly host: MoveItHost, private readonly target: Target, private readonly tell: (text: SrfViz.Said, level: string) => void) {}

  async send(planOnly: boolean, preset = '') {
    const { target } = this, { values } = target;
    if (target.follow) {
      // 첫 진입 후 필드를 건드리지 않았으면 지금 TCP를 목표로 삼는다.
      const tcp = this.host.urdfLinkFrames().find(({ name }) => name === 'end_effector_link')?.point as unknown as Point | undefined;  // point 는 [x, y, z] 라 x · y · z 가 비어 나간다: 옮기기 전 화면도 그랬다. 고칠지는 사용자가 정한다
      if (tcp) {
        (['x', 'y', 'z'] as const).forEach((axis) => target.set(axis, String(tcp[axis])));
        target.set('pitch', String(target.pitch));
      }
    }
    target.follow = false;
    try {
      const { accepted, goal_id, error, result } = await this.host.sendGoal('moveit/send_goal', {
        x: Number(values.x), y: Number(values.y), z: Number(values.z), pitch: Number(values.pitch), grip: Number(values.grip), speed: Number(values.speed) || 1.0,
        planner_id: this.planner.value, controller: this.controller.value, cartesian: this.cartesian, plan_only: planOnly, ...(preset && { preset }),
      }, { feedback: (now) => this.tell(`MoveIt: ${progressText(now)}`, 'warn') });
      if (!accepted) return this.tell(t((tr) => `MoveIt: ${error || tr(key('goal_refused'))}`), 'warn');
      this.goal = goal_id;
      this.tell(t(key(planOnly ? 'plan_request' : 'execute_request')), 'warn');
      result.catch((failure: Error) => { if (goal_id === this.goal) this.tell(`MoveIt: ${failure.message}`, 'bad'); });
    } catch (error) {
      this.tell(t((tr) => `${tr('recycling-ws.manipulator.moveit_failed')}: ${(error as Error).message}`), 'bad');
    }
  }

  /** plans to the target a moment later, not while it is dragged */
  preview() {
    if (this.target.dragging) return;
    const { window } = this.host;
    window.clearTimeout(this.previewTimer);
    this.previewTimer = window.setTimeout(() => this.send(true), 180);
  }

  /** 컨트롤러 전환 없음 — joint_state_mux 가 MoveIt · 손 조작을 고른다 */
  pose(preset: string) {
    this.target.follow = false;
    this.host.setArmTorque(true);
    this.send(false, preset);
  }

  /** the target back to where the arm is */
  current() {
    const { target } = this;
    Object.assign(target, { hold: false, at: 0, follow: true });
    const now = parseFields(this.host.latest('moveit_state')?.data), tcp = (now.get('tcp') || '0,0,0').split(',').map(Number);
    (['x', 'y', 'z'] as const).forEach((axis, i) => target.set(axis, String(tcp[i] || 0)));
    target.set('pitch', String(Number(now.get('pitch')) || 0));
    target.set('grip', String(Number(now.get('grip')) || 0));
    this.preview();
  }

  async cancel() {
    try {
      const { ok } = await this.host.cancelGoal('moveit/cancel', { goal_id: this.goal });
      this.tell(t(key(ok ? 'cancel_request' : 'no_goal_to_cancel')), ok ? 'warn' : 'bad');
    } catch (error) {
      this.tell(t((tr) => `${tr(key('cancel_failed'))}: ${(error as Error).message}`), 'bad');
    }
  }

  /** shows a point of the planned path, the one the slider has a moment later */
  scrub(index: () => number) {
    const { window } = this.host;
    window.clearTimeout(this.scrubTimer);
    this.scrubTimer = window.setTimeout(() => {
      this.host.callService('moveit/scrub', { index: index() }).catch((error: Error) => this.tell(t((tr) => `${tr(key('preview_failed'))}: ${error.message}`), 'bad'));
    }, 60);
  }
}
