import { say, t } from 'srf-viz/i18n';
import type { Fleet } from '../fleet/Fleet.ts';
import type { SwarmHost } from '../SwarmHost.ts';
import type { Pictures } from './Pictures.ts';
import { sample } from './sample.ts';
import { H, W } from './size.ts';

/** 그림판: 손으로 · 글자로 · 그림 파일로 그리고, 드론으로는 어떻게 보이나를 띄우기 전에 보인다 */
export class Drawing {
  readonly paper: HTMLCanvasElement;
  readonly press: Record<string, () => void>;
  private readonly ink: CanvasRenderingContext2D;
  private readonly fly: HTMLButtonElement;
  private photo: HTMLCanvasElement | null = null;  // 넣은 사진 그대로: 다듬는 값을 바꾸면 여기서 다시
  private pen: [number, number] | null = null;
  private drawnFor?: number;

  constructor(private readonly host: SwarmHost, readonly page: HTMLElement, private readonly fleet: Fleet, private readonly pictures: Pictures) {
    this.paper = page.querySelector<HTMLCanvasElement>('.sw-paper')!;
    this.ink = this.paper.getContext('2d')!;
    this.fly = page.querySelector<HTMLButtonElement>('.fly-now')!;
    const { paper, ink } = this, color = this.input('color'), text = this.input('words'), file = this.input('picture-file'), rub = this.input('rub');
    say(color, t('swarm.draw.color'), 'title');
    say(text, t('swarm.draw.text'), 'placeholder');
    say(this.input('background'), t('swarm.draw.background'), 'title');
    paper.addEventListener('pointerdown', (e) => { paper.setPointerCapture(e.pointerId); const pen = this.pen = this.spot(e); ink.globalCompositeOperation = rub.checked ? 'destination-out' : 'source-over'; ink.fillStyle = color.value; ink.beginPath(); ink.arc(...pen, 5, 0, 7); ink.fill(); });
    paper.addEventListener('pointermove', (e) => { if (!this.pen) return; const next = this.spot(e); ink.strokeStyle = color.value; ink.lineWidth = 10; ink.lineCap = 'round'; ink.beginPath(); ink.moveTo(...this.pen); ink.lineTo(...next); ink.stroke(); this.pen = next; });
    paper.addEventListener('pointerup', () => { this.pen = null; this.photo = null; this.sketch(); });
    text.addEventListener('input', () => { this.photo = null; this.wipe(); if (text.value.trim()) ink.drawImage(pictures.writing(text.value.trim(), color.value), 0, 0); this.sketch(); });
    file.addEventListener('change', () => { if (file.files![0]) this.load(file.files![0]); file.value = ''; });
    this.input('background').addEventListener('input', () => this.refine());
    this.input('outline').addEventListener('change', () => this.refine());
    this.press = {
      'choose-picture': () => file.click(),
      'clear-paper': () => { this.wipe(); this.photo = null; text.value = ''; this.sketch(); },
    };
  }

  /** 파일 고르기 · 끌어다 놓기 · 붙여넣기 */
  async load(blob: Blob) {
    try { this.photo = await this.pictures.fit(blob); } catch { return this.host.toast(t('swarm.draw.not_a_picture')); }
    this.input('words').value = ''; this.refine(); this.fly.scrollIntoView({ block: 'nearest' });
  }
  /** 0.2 초마다, 이 쪽이 보이는 동안 */
  update() { if (this.drawnFor !== this.count()) this.sketch(); }

  private input(name: string) { return this.page.querySelector<HTMLInputElement>(`input.${name}`)!; }
  private spot(e: PointerEvent): [number, number] { const r = this.paper.getBoundingClientRect(); return [(e.clientX - r.left) * W / r.width, (e.clientY - r.top) * H / r.height]; }
  private wipe() { this.ink.globalCompositeOperation = 'source-over'; this.ink.clearRect(0, 0, W, H); }
  private refine() { if (!this.photo) return; this.wipe(); this.ink.drawImage(this.pictures.cut(this.photo, +this.input('background').value, this.input('outline').checked), 0, 0); this.sketch(); }
  // 고른 것이 없으면 모두로 센다
  private count() { return this.fleet.chosen().length || this.fleet.drones.size; }
  private sketch() {
    const n = this.count(), seen = n ? sample(this.paper, n) : null, g = this.page.querySelector<HTMLCanvasElement>('.sw-dots')!.getContext('2d')!;
    this.drawnFor = n; this.fly.disabled = !seen;
    g.clearRect(0, 0, W, H); say(this.page.querySelector<HTMLElement>('.with-drones')!, t('swarm.draw.with_drones', n));
    if (!seen) return;
    seen.points.forEach(([x, y], i) => { const at = [W / 2 + x, H / 2 - y] as const, c = seen.colors[i].map((v) => Math.round(v * 255)).join(), glow = g.createRadialGradient(...at, 0, ...at, 7); glow.addColorStop(0, `rgb(${c})`); glow.addColorStop(.3, `rgba(${c},.8)`); glow.addColorStop(1, `rgba(${c},0)`); g.fillStyle = glow; g.beginPath(); g.arc(...at, 7, 0, 7); g.fill(); });
  }
}
