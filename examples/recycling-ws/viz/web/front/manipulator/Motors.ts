import { t } from 'srf-viz/i18n';

const FAULTS: [bit: number, name: string][] = [[1, 'voltage'], [4, 'overheat'], [8, 'encoder'], [16, 'electric_shock'], [32, 'overload']];  // Dynamixel 하드웨어 에러 비트

/** arm_status: err= · temp=, joint1~4 · gripper 순서 (사용자 2026-12-14) */
export class Motors {
  /** '' = none */
  readonly faults: SrfViz.Said[] = ['', '', '', '', ''];
  readonly celsius: number[] = [];

  /** the errors when there are any */
  hear(text: string): string | null {
    const error = /err=([^;]+)/.exec(text)?.[1], temperatures = /temp=([^;]+)/.exec(text)?.[1].split(',').map(Number) ?? [];
    for (let index = 0; index < 5; ++index) {
      const celsius = this.celsius[index] = temperatures[index];
      const bits = Number(error?.split(',')[index]);  // x = 모른다 (막 켰다)
      const names = Number.isFinite(bits) ? FAULTS.filter(([bit]) => bits & bit).map(([, name]) => `recycling-ws.manipulator.${name}`) : [];
      if (celsius >= 70) names.push(`${celsius}°C`);  // XM430 한계 80°C
      this.faults[index] = names.length ? t((tr) => names.map((name) => tr(name)).join(' · ')) : '';
    }
    return error && !/^[0x](,[0x])*$/.test(error) ? error : null;
  }
}
