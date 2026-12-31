export type Field = 'x' | 'y' | 'z' | 'pitch' | 'grip' | 'speed';
/** what a drag of the target changes */
export type Mode = 'xy' | 'z' | 'pitch' | 'grip';

/** The target of the arm that the panel (numbers) and the tab (drag) share, and what it follows now */
export class Target {
  /** m, degrees, the grip mm: as they stand on the buttons */
  readonly values: Record<Field, string> = { x: '0.334', y: '0', z: '0.318', pitch: '0', grip: '0', speed: '1' };
  mode: Mode = 'xy';
  /** the tip of the arm (첫 진입: 서버의 옛 target 대신 실제 TCP 에 마커) */
  follow = true;
  dragging = false;
  /** dragged, until the robot has the new target (holdKey = the one before) */
  hold = false;
  holdKey = '';
  /** when it was edited last (performance.now) */
  at = 0;
  /** of the arm now */
  pitch = 0;
  private initialized = false;

  constructor(private readonly changed: (field: Field) => void) {}

  set(field: Field, value: string) {
    this.values[field] = value;
    this.changed(field);
  }

  /** where the arm is now (moveit_state): the target goes along while it follows the tip */
  heard(tcp: string, pitch: string, grip: string) {
    if (Number.isFinite(Number(pitch))) this.pitch = Number(pitch);
    const at = tcp.split(',').map(Number);
    if (!(this.follow || !this.initialized) || at.length < 3 || !at.every(Number.isFinite)) return;
    (['x', 'y', 'z'] as const).forEach((axis, i) => this.set(axis, String(at[i])));
    if (Number.isFinite(Number(pitch))) this.set('pitch', pitch);
    if (Number.isFinite(Number(grip))) this.set('grip', grip);
    this.initialized = true;
  }
}
