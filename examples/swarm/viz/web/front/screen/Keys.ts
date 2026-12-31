import type { Field } from '../field/Field.ts';
import type { Fleet } from '../fleet/Fleet.ts';

const PAN: Record<string, number[]> = { arrowleft: [-1, 0], arrowright: [1, 0], arrowup: [0, 1], arrowdown: [0, -1] };

/** 열쇠: 명령, 묶음 (Ctrl + 숫자로 두고 숫자로 고른다), 둘러보기. 화면이 보이는 동안만 듣는다 */
export class Keys {
  private tapped = { key: '', when: 0 };

  /** press: 열쇠 하나 → 하는 일 · find: 찾기로 간다 (/) */
  constructor(private readonly window: Window, private readonly field: Field, private readonly fleet: Fleet, private readonly press: Record<string, () => void>, private readonly find: () => void) {}
  listen(on: boolean) { if (on) this.window.addEventListener('keydown', this.down, true); else this.window.removeEventListener('keydown', this.down, true); }

  private readonly down = (e: KeyboardEvent) => {
    // 스페이스는 단추 · 슬라이더 · 체크에 가 있어도 모두 정지다 (단추는 Enter 로 누른다). 글을 적는 칸만 뺀다
    const { tagName, type } = e.target as HTMLInputElement, key = e.key.toLowerCase();
    if (/^(INPUT|TEXTAREA|SELECT)$/.test(tagName || '') && (key !== ' ' || /^(text|search|textarea)$/.test(type))) return;
    const { field: { cam }, fleet } = this, digit = /^Digit([1-9])$/.exec(e.code || '')?.[1];
    if (digit) {
      if (e.ctrlKey || e.metaKey || e.altKey) { if (fleet.selected.size) fleet.groups[digit] = fleet.chosen(); }
      else if (fleet.groups[digit]) {
        fleet.pick(fleet.groups[digit], e.shiftKey);
        if (this.tapped.key === digit && performance.now() - this.tapped.when < 400 && fleet.chosen().length) [cam.x, cam.y] = fleet.middle(fleet.chosen());  // 두 번: 거기로
        this.tapped = { key: digit, when: performance.now() };
      } else return;
    } else if (e.ctrlKey || e.metaKey || e.altKey) return;
    else if (key === '/') this.find();
    else if (this.press[key]) { if (!e.repeat) this.press[key](); }
    else if (PAN[key]) { const [a, b] = PAN[key], c = Math.cos(cam.yaw), s = Math.sin(cam.yaw), k = cam.distance * .06; cam.x += k * (a * c + b * s); cam.y += k * (-a * s + b * c); }
    else return;
    e.preventDefault(); e.stopPropagation();
  };
}
