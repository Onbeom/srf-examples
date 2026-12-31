import type { Goals } from '../Goals.ts';
import type { Mode, Target } from '../Target.ts';
import type { Camera } from './Camera.ts';
import type { TargetDrawing } from './TargetDrawing.ts';

const clamp = (value: number, min: number, max: number) => Math.max(min, Math.min(max, value));

// MoveIt 뷰에서 TCP target을 직접 드래그한다.
// Ctrl+가로=Pitch, Ctrl+세로=Grip, Shift=Z, Alt=Grip.
/** The pointer on the MoveIt tab: drags the target when it was pressed, else turns the camera; the wheel is the zoom */
export class TargetDrag {
  private on = false;
  private mode: Mode | 'orbit' | 'pitch_grip' = 'xy';
  /** Ctrl 드래그에서 첫 이동 방향으로 축을 고정 */
  private axis: 'pitch' | 'grip' | null = null;
  private last = { x: 0, y: 0 };

  constructor(private readonly canvas: HTMLCanvasElement, private readonly camera: Camera, private readonly target: Target, private readonly goals: Goals, private readonly drawing: TargetDrawing) {
    canvas.style.touchAction = 'none';
    canvas.addEventListener('contextmenu', (event) => event.preventDefault());
    canvas.addEventListener('pointerdown', (event) => this.down(event));
    canvas.addEventListener('pointermove', (event) => this.move(event));
    canvas.addEventListener('pointerup', (event) => this.up(event));
    canvas.addEventListener('pointercancel', () => { this.on = false; target.dragging = false; });
    canvas.addEventListener('wheel', (event) => {
      event.preventDefault();
      camera.zoom(event.deltaY < 0);
    }, { passive: false });
  }

  private down(event: PointerEvent) {
    const { canvas, target } = this, rect = canvas.getBoundingClientRect();
    const hit = this.drawing.isAt(event.clientX - rect.left, event.clientY - rect.top);
    if (hit && target.follow) {
      // 필드는 state 핸들러가 현재 TCP로 계속 맞춰 놓았다. 여기서는 추적만 끈다.
      target.follow = false;
    }
    this.on = true;
    this.mode = event.button === 2 || !hit ? 'orbit'
      : event.altKey ? 'grip'
      : event.shiftKey ? 'z'
      : event.ctrlKey || event.metaKey ? 'pitch_grip' : target.mode;
    this.axis = null;
    this.last = { x: event.clientX, y: event.clientY };
    target.dragging = this.mode !== 'orbit';
    canvas.setPointerCapture(event.pointerId);
    event.preventDefault();
  }

  private move(event: PointerEvent) {
    if (!this.on) return;
    const { target, target: { values }, goals, mode } = this;
    const dx = event.clientX - this.last.x;
    const dy = event.clientY - this.last.y;
    this.last = { x: event.clientX, y: event.clientY };
    const step = 0.0015;
    if (mode === 'orbit') {
      this.camera.turn(dx, dy);
    } else if (mode === 'grip') {
      target.set('grip', clamp(Number(values.grip) - dy * 0.1, 0, 27).toFixed(1));
      goals.preview();
    } else if (mode === 'z') {
      target.set('z', clamp(Number(values.z) - dy * step, 0.02, 0.7).toFixed(4));
    } else if (mode === 'pitch') {
      target.set('pitch', clamp(Number(values.pitch) + dx * 0.25, -90, 90).toFixed(2));
    } else if (mode === 'pitch_grip') {
      // Ctrl 드래그: 처음 움직인 축으로 고정한다. 가로=Pitch, 세로=Grip.
      if (this.axis === null && (Math.abs(dx) > 1 || Math.abs(dy) > 1)) {
        this.axis = Math.abs(dx) >= Math.abs(dy) ? 'pitch' : 'grip';
      }
      if (this.axis === 'pitch') {
        target.set('pitch', clamp(Number(values.pitch) + dx * 0.25, -90, 90).toFixed(2));
      } else if (this.axis === 'grip') {
        target.set('grip', clamp(Number(values.grip) - dy * 0.1, 0, 27).toFixed(1));
      }
      goals.preview();
    } else {
      const { x, y } = this.camera.worldMove(dx, dy, step);
      target.set('x', clamp(Number(values.x) + x, -0.40, 0.55).toFixed(4));
      target.set('y', clamp(Number(values.y) + y, -0.45, 0.45).toFixed(4));
    }
    // 드래그 중에는 네트워크로 보내지 않는다. 마커는 로컬 입력값으로 즉시 움직이고
    // (draw()가 target.dragging일 때 입력값을 그린다), 손을 뗄 때 한 번만 보낸다.
    // orbit 중에는 local 값으로 취급하면 안 된다. 그러면 회전 중 TCP target이
    // 입력 필드 값으로 250ms 동안 튀었다가 제자리로 돌아온다.
    if (mode !== 'orbit') {
      target.at = performance.now();
    }
    event.preventDefault();
  }

  private up(event: PointerEvent) {
    const { target } = this;
    if (this.on && this.mode !== 'orbit') {
      target.at = performance.now();
      target.hold = true;
      target.holdKey = this.drawing.serverKey();
      this.goals.preview();
    }
    this.on = false;
    target.dragging = false;
    event.preventDefault();
  }
}
