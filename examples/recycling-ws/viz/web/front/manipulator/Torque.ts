import type { ManipulatorHost } from './ManipulatorHost.ts';

/** 관절별 토크 (사용자 2026-12-10: 토크 먹힌 관절만 따로) */
export class Torque {
  readonly held = [true, true, true, true, true];

  constructor(private readonly host: ManipulatorHost, private readonly changed: () => void, private readonly failed: (error: Error) => void) {}

  get any() { return this.held.some(Boolean); }

  all(on: boolean) {
    this.held.fill(on);
    this.host.setArmTorque(on);
    this.changed();
  }

  one(index: number, on: boolean) {
    this.held[index] = on;
    this.host.callService('arm/set_torque_joints', { mask: this.held.map((_, k) => (k === index ? (on ? '1' : '0') : '')).join(',') }).catch(this.failed);
    this.changed();
  }
}
