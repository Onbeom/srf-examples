import { say, t } from 'srf-viz/i18n';
import { button, elementOf } from 'srf-viz/util';
import type { SwarmHost } from '../SwarmHost.ts';
import type { Pictures } from './Pictures.ts';
import type { sample } from './sample.ts';

const MOST = 30;  // 장면

/** 장면 하나. dots: 드론 수 → 그 수로 그린 점 */
export interface Shot { image: HTMLCanvasElement; hold: number; dots: Record<number, ReturnType<typeof sample>> }

/** 쇼의 장면들과 빠르기 · 되풀이: 차례를 끌어 바꾸고, 파일로 두고 연다 */
export class Film {
  shots: Shot[];
  speed = 2;
  loop = true;
  version = 0;  // 바뀔 때마다 하나씩
  readonly press: Record<string, () => void>;
  private moving: number | null = null;  // 끌고 있는 장면

  constructor(private readonly host: SwarmHost, private readonly page: HTMLElement, private readonly pictures: Pictures) {
    this.shots = (['heart', 'rocket', 'star', 'smile'] as const).map((name) => ({ image: pictures.picture(name), hold: 4, dots: {} }));
    const speed = page.querySelector<HTMLInputElement>('input.speed')!, loop = page.querySelector<HTMLInputElement>('input.loop')!, file = page.querySelector<HTMLInputElement>('input.show-file')!;
    say(speed, t('swarm.draw.speed'), 'title');
    speed.addEventListener('input', () => { this.speed = +speed.value; this.changed(); });
    loop.addEventListener('change', () => { this.loop = loop.checked; this.changed(); });
    file.addEventListener('change', async () => {
      try { await this.open(await file.files![0].text()); speed.value = String(this.speed); loop.checked = this.loop; } catch { host.toast(t('swarm.draw.not_a_show')); }
      file.value = '';
    });
    this.press = { 'open-show': () => file.click(), 'save-show': () => this.save() };
    this.changed();
  }

  add(paper: HTMLCanvasElement) {
    if (this.shots.length >= MOST) return;
    const image = this.pictures.blank();
    image.getContext('2d')!.drawImage(paper, 0, 0);
    this.shots.push({ image, hold: 4, dots: {} });
    this.changed();
    this.host.toast(t('swarm.draw.added', this.shots.length));
  }

  private async open(text: string) {
    const given = JSON.parse(text), shots: Shot[] = [];
    if (!Array.isArray(given.scenes) || !given.scenes.length || given.scenes.length > MOST) throw 0;
    for (const one of given.scenes) {
      const [, bytes] = /^data:image\/png;base64,([A-Za-z0-9+/=]+)$/.exec(one.image)!;
      shots.push({ image: await this.pictures.fit(new Blob([Uint8Array.from(atob(bytes), (c) => c.charCodeAt(0))], { type: 'image/png' })), hold: Math.min(600, Math.max(0, +one.hold || 0)), dots: {} });
    }
    this.shots = shots; this.loop = !!given.loop; this.speed = Math.min(3, Math.max(.5, +given.speed || 2));
    this.changed();
  }
  private save() {
    const { window } = this.host, a = elementOf(window.document)('a');
    const url = URL.createObjectURL(new Blob([JSON.stringify({ speed: this.speed, loop: this.loop, scenes: this.shots.map((one) => ({ image: one.image.toDataURL(), hold: one.hold })) })], { type: 'application/json' }));
    a.href = url; a.download = 'show.json'; a.click();
    window.setTimeout(() => URL.revokeObjectURL(url), 1000);
  }

  private changed() {
    this.version++;
    this.page.querySelector('.tell')!.textContent = `${this.speed.toFixed(1)} m/s`;
    this.page.querySelector('.strip')!.replaceChildren(...this.shots.map((one, i) => this.row(one, i)));
  }
  private row(one: Shot, i: number) {
    const element = elementOf(this.host.window.document), row = element('div', 'sw-scene'), hold = element('input'), box = element('label', 'sw-line');
    row.draggable = true;
    Object.assign(hold, { type: 'number', min: 0, max: 600, step: 1, value: one.hold });
    say(hold, t('swarm.draw.hold'), 'title');
    hold.addEventListener('change', () => { one.hold = Math.min(600, Math.max(0, +hold.value || 0)); this.changed(); });
    box.append(hold, element('span', 'sw-dim', t('swarm.draw.seconds')));
    row.append(element('span', 'sw-dim', `${i + 1}`), one.image, box);
    const remove = button(row, '✕', () => { this.shots.splice(i, 1); this.changed(); });
    say(remove, t('swarm.draw.remove'), 'title'); remove.style.padding = '2px';
    row.addEventListener('dragstart', (e) => { this.moving = i; e.dataTransfer!.effectAllowed = 'move'; });
    row.addEventListener('dragover', (e) => { if (this.moving === null) return; e.preventDefault(); row.classList.add('over'); });
    row.addEventListener('dragleave', () => row.classList.remove('over'));
    row.addEventListener('dragend', () => { this.moving = null; });
    row.addEventListener('drop', (e) => { e.preventDefault(); if (this.moving === null) return; this.shots.splice(i, 0, ...this.shots.splice(this.moving, 1)); this.moving = null; this.changed(); });
    return row;
  }
}
