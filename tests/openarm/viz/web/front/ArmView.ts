// The OpenArm tab: both arms, and at the TCP of each a handle to drag (ArmHandle.ts). The see-through arm is where the joints would go; letting go plans the way there (PlanPlayer.ts). Its two fingers open the gripper
import { tr } from 'srf-viz/i18n';
import { Scene3d } from 'srf-viz/scene3d';
import type { Part } from 'srf-viz/tip_handle';
import { ArmHandle, type HandleHost } from './ArmHandle.ts';
import type { ArmMover } from './ArmMover.ts';
import { ArmWays, GHOST, NO_WAY } from './ArmWays.ts';
import definePlanBar, { type PlanBar } from './PlanBar.ts';
import { PlanPlayer } from './PlanPlayer.ts';

export type ArmViewHost = { latest(name: 'robot_description'): { data: string } | undefined } & HandleHost;
interface Hit { arm: ArmHandle; part: Part }

export class ArmView {
  private scene = new Scene3d({ yaw: 1.15, pitch: 1.1, distance: 1.2, tx: 0.1, ty: 0, tz: 0.42 });  // from the front, a little above
  private ways: ArmWays;
  private player: PlanPlayer;
  private arms: ArmHandle[] = [];
  private urdf = '';
  private note = { text: '', until: 0 };
  private drag: { pointer: number; hit: Hit | null; pan: boolean; x: number; y: number } | null = null;
  private over: Hit | null = null;

  constructor(private host: ArmViewHost, private mover: ArmMover) {
    const bar = document.createElement(definePlanBar(window)) as PlanBar;
    this.ways = new ArmWays(this.scene, host, mover);
    this.player = new PlanPlayer(host, mover, bar, () => this.letGo());
    host.addView({ id: 'openarm', title: 'OpenArm' }).panel.append(this.scene.canvas, bar);
    this.listen();
    requestAnimationFrame(() => this.draw());
    window.addEventListener('app-reference', () => { this.letGo(); this.drag = null; });
  }

  private letGo() {
    for (const arm of this.arms) arm.letGo();
    this.player.forget();
  }

  /** what is under the pointer: a ball first (of two the one in front), then the nearest finger, arrow or ring */
  private pick(x: number, y: number, touch: boolean): Hit | null {
    const balls = this.arms.flatMap((arm) => { const depth = arm.ballAt(x, y, touch); return depth === null ? [] : [{ arm, depth }]; }).sort((a, b) => a.depth - b.depth);
    if (balls.length) return { arm: balls[0].arm, part: { kind: 'free' } };
    const parts = this.arms.flatMap((arm) => { const near = arm.nearest(x, y, touch); return near ? [{ arm, ...near }] : []; }).sort((a, b) => a.far - b.far);
    return parts[0] ?? null;
  }

  private listen() {
    const { scene } = this, { canvas } = scene;
    canvas.addEventListener('pointerdown', (event) => {
      if (this.drag) return;
      const [x, y] = scene.inside(event), hit = event.button === 0 ? this.pick(x, y, event.pointerType === 'touch') : null;
      if (hit && hit.part.kind !== 'finger') {  // a new pose: what was planned is over
        for (const arm of this.arms) if (arm !== hit.arm) arm.letGo();
        this.player.forget();
      }
      this.drag = { pointer: event.pointerId, hit, pan: event.button === 2 || event.shiftKey, x, y };
      canvas.setPointerCapture(event.pointerId);
      event.preventDefault();
    });
    canvas.addEventListener('pointermove', (event) => {
      const [x, y] = scene.inside(event), { drag } = this;
      if (drag && drag.pointer !== event.pointerId) return;  // a second finger
      if (!drag) {
        this.over = this.pick(x, y, false);
        canvas.style.cursor = this.over ? 'grab' : 'default';
        return;
      }
      if (drag.hit) drag.hit.arm.dragTo(drag.hit.part, drag, x, y);
      else scene.look(x - drag.x, y - drag.y, drag.pan);
      [drag.x, drag.y] = [x, y];
    });
    canvas.addEventListener('pointerup', (event) => {
      if (this.drag?.pointer !== event.pointerId) return;
      const { hit } = this.drag;
      this.drag = null;
      if (hit?.part.kind !== 'finger') return void (hit && this.drop(hit.arm));
      if (!hit.arm.openGripper()) this.tell(tr('openarm.move_is_off'));
    });
    canvas.addEventListener('pointercancel', (event) => {
      if (this.drag?.pointer !== event.pointerId) return;
      const { hit } = this.drag;
      if (hit?.part.kind === 'finger') hit.arm.dropFingers();  // the plan of the arm stays
      else if (hit) this.letGo();
      this.drag = null;
    });
  }

  private drop(arm: ArmHandle) {
    if (!arm.held || !arm.goal) return;
    if (arm.goal.reached && !arm.aim()) return void this.player.ask(arm);
    this.tell(tr(arm.goal.reached ? 'openarm.still_moving' : 'openarm.out_of_reach'));
    this.letGo();
  }

  private tell(text: string) { this.note = { text, until: performance.now() + 4000 }; }

  private draw() {
    requestAnimationFrame(() => this.draw());
    const { host, scene, player } = this, { context, canvas } = scene;
    player.step(performance.now());
    if (!scene.begin()) return;
    const text = host.latest('robot_description')?.data ?? '';
    if (text !== this.urdf) {
      this.urdf = text, this.arms = text ? ArmHandle.of(text, host, scene, this.mover) : [];
      this.drag = this.over = null;
      player.forget();
    }
    scene.parts(host.urdfVisuals());
    const links = host.urdfTransforms();
    if (links) this.ways.draw(links);
    const running = new Set(this.mover.running().flatMap(({ plan }) => plan.joints));
    for (const arm of this.arms) {
      if (running.has(arm.joints[0].name) && !arm.goal) continue;  // ways shows it
      const played = player.playing(arm), q = played ?? arm.goal?.q ?? arm.aim();
      if (q && links) this.ways.ghost(arm.posed(q), links, played || arm.goal?.reached !== false ? GHOST : NO_WAY);
    }
    player.draw(scene);
    const lit = this.drag ? this.drag.hit : this.over;
    for (const arm of this.arms) arm.draw(lit?.arm === arm ? lit.part : null);

    context.font = '12px system-ui';
    context.fillStyle = '#8fa3bd';
    context.fillText(tr('openarm.how_to_drag'), 12, canvas.clientHeight - 12);
    if (performance.now() < this.note.until) context.fillStyle = '#ffb36b', context.font = '600 14px system-ui', context.fillText(this.note.text, 12, 24);
  }
}
