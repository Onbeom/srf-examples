import { say, t } from 'srf-viz/i18n';

const HOLD = 800;  // ms

/** 길게 눌러야 뜬다 (마우스 · Enter). 그 사이에 손을 떼거나 letGo 가 오면 없던 일이다 */
export class LaunchButton {
  private held = 0;

  constructor(private readonly window: Window, private readonly button: HTMLButtonElement, launch: () => void) {
    say(button, t('swarm.show.hold_to_launch'), 'title');
    const down = () => {
      if (button.disabled || this.held) return;
      button.classList.add('held');
      this.held = window.setTimeout(() => { this.letGo(); launch(); }, HOLD);
    };
    button.addEventListener('contextmenu', (e) => e.preventDefault());  // 휴대폰의 길게 누르기
    button.addEventListener('pointerdown', down);
    for (const name of ['pointerup', 'pointerleave', 'pointercancel', 'blur', 'keyup']) button.addEventListener(name, () => this.letGo());
    button.addEventListener('keydown', (e) => { if (e.key === 'Enter') { e.preventDefault(); if (!e.repeat) down(); } });
  }
  letGo() { this.window.clearTimeout(this.held); this.held = 0; this.button.classList.remove('held'); }
}
