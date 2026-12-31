import { say, t, tr } from 'srf-viz/i18n';
import type { Ghost } from '../field/Field.ts';
import { SAFE, type Check } from './Check.ts';
import { clock } from './clock.ts';
import type { Film } from './Film.ts';
import { H, W } from './size.ts';

/** 쇼의 시간표: 장면 · 가까움 · 빠르기. 끌면 그때의 자리를 유령으로 미리 본다 */
export class Timeline {
  readonly press: Record<string, () => void>;
  private readonly canvas: HTMLCanvasElement;
  private cursor: number | null = null;  // s: 시간표를 끌어 미리 보는 때
  private playing: { when: number; from: number } | null = null;

  /** root: 화면 전체 (장면 줄은 쇼의 쪽에 있다) */
  constructor(private readonly window: Window, private readonly root: HTMLElement, private readonly check: Check, private readonly film: Film) {
    const canvas = this.canvas = this.find<HTMLCanvasElement>('.sw-time canvas');
    canvas.addEventListener('pointerdown', (e) => { canvas.setPointerCapture(e.pointerId); this.scrub(e); });
    canvas.addEventListener('pointermove', (e) => { if (e.buttons & 1) this.scrub(e); });
    canvas.addEventListener('dblclick', () => { this.cursor = null; });
    check.rewind = (playing) => { this.cursor = null; if (playing) this.playing = null; };
    this.press = {
      'pause-show': () => check.pause(),
      'play-ghost': () => { this.playing = this.playing ? null : { when: performance.now(), from: this.cursor ?? 0 }; },
    };
  }

  private find<T extends HTMLElement = HTMLElement>(selector: string) { return this.root.querySelector<T>(selector)!; }
  private scrub(e: PointerEvent) { const r = this.canvas.getBoundingClientRect(), seen = this.check.plan?.seen; if (seen) this.playing = null, this.cursor = Math.max(0, Math.min(seen.duration, (e.clientX - r.left - 74) / (r.width - 84) * seen.duration)); }
  // 지금 쇼의 어디인가 (s). 도는 쇼는 첫 장면으로 돌아온 다음부터 되풀이한다
  private at() {
    const f = this.check.flying, seen = this.check.plan?.seen;
    if (!f || !seen) return null;
    const now = Math.max(0, Math.min(f.paused || Infinity, Date.now() / 1000) - f.start), first = seen.legs[0].leave, last = seen.legs.at(-1)!.leave;
    return now <= last ? now : this.film.loop ? first + (now - first) % (last - first) : last;
  }
  ghost(): Ghost | null {
    const seen = this.check.plan?.seen;
    if (this.playing && seen) { this.cursor = this.playing.from + (performance.now() - this.playing.when) / 1000; if (this.cursor >= seen.duration) this.playing = null, this.cursor = null; }
    const { cursor } = this;
    if (!seen || cursor === null) return null;
    const k = Math.min(seen.tracks.length - 1.001, cursor / seen.step), a = seen.tracks[Math.floor(k)], b = seen.tracks[Math.floor(k) + 1], f = k % 1, n = this.check.plan!.order.units.length, leg = Math.max(0, seen.legs.findLastIndex((l) => l.depart <= cursor));
    const point = (row: number[], i: number) => [row[3 * i], row[3 * i + 1], row[3 * i + 2]], from = Math.max(0, Math.floor(seen.legs[leg].depart / seen.step)), to = Math.min(seen.tracks.length - 1, Math.ceil(seen.legs[leg].arrive / seen.step));
    return { points: Array.from({ length: n }, (_, i) => point(a, i).map((v, j) => v + (b[3 * i + j] - v) * f)), colors: seen.colors[leg], paths: Array.from({ length: n }, (_, i) => [point(seen.tracks[from], i), point(seen.tracks[to], i)]) };
  }
  draw() {
    const { canvas } = this, r = canvas.parentElement!.getBoundingClientRect(), ratio = Math.min(2, this.window.devicePixelRatio || 1), g = canvas.getContext('2d')!, seen = this.check.plan?.seen, f = this.check.flying;
    if (!r.width) return;
    if (canvas.width !== Math.round(r.width * ratio) || canvas.height !== Math.round(r.height * ratio)) canvas.width = Math.round(r.width * ratio), canvas.height = Math.round(r.height * ratio);
    g.setTransform(ratio, 0, 0, ratio, 0, 0); g.clearRect(0, 0, r.width, r.height); g.font = '11px system-ui'; g.textBaseline = 'middle';
    const halt = this.find<HTMLButtonElement>('.halt'), play = this.find<HTMLButtonElement>('.play'), what = this.find('.what');
    halt.disabled = !f; say(halt, f?.waiting ? t('swarm.show.without') : f?.paused ? t('swarm.show.resume') : t('swarm.show.pause')); play.disabled = !seen || !!f; play.classList.toggle('on', !!this.playing);
    const live = this.at(), now = this.cursor ?? live;
    if (!seen) { what.textContent = tr('swarm.show.nothing_yet'); return; }
    const x = (s: number) => 74 + s / seen.duration * (r.width - 84), leg = seen.legs.findLastIndex((l) => l.depart <= (now ?? 0)), one = seen.legs[Math.max(0, leg)];
    const state = f ? (f.waiting ? tr('swarm.show.is_waiting') : f.paused ? tr('swarm.show.is_paused') : tr('swarm.show.is_flying')) : now !== null ? tr('swarm.show.is_ghost') : tr('swarm.show.is_ready');
    what.textContent = `${state} · ${clock(now ?? 0)} / ${clock(seen.duration)} · ${tr('swarm.show.scene', one.scene + 1, this.check.plan!.order.scenes.length)} · ${(now ?? 0) < one.arrive ? tr('swarm.show.moving') : tr('swarm.show.holding')}`;
    [...this.find('.strip').children].forEach((row, i) => row.classList.toggle('now', now !== null && i === one.scene));
    // 장면
    g.fillStyle = '#8b9cb8'; g.fillText(tr('swarm.show.scenes'), 8, 24);
    for (const l of seen.legs) {
      g.fillStyle = '#16233a'; g.fillRect(x(l.depart), 6, x(l.arrive) - x(l.depart) - 1, 36);
      g.fillStyle = '#24528f'; g.fillRect(x(l.arrive), 6, Math.max(2, x(l.leave) - x(l.arrive) - 1), 36);
      const image = this.film.shots[l.scene]?.image, wide = Math.min(52, x(l.leave) - x(l.depart) - 6);
      if (image && wide > 14) g.drawImage(image, x(l.arrive) - wide / 2, 8, wide, wide * H / W);
    }
    // 가까움 · 빠르기: 저마다의 줄에
    const chart = (y: number, high: number, values: number[], top: number, limit: number, over: boolean, label: string, tint: string, unit: string) => {
      g.fillStyle = '#8b9cb8'; g.fillText(label, 8, y + 9);
      const k = Math.min(values.length - 1, Math.round((now ?? 0) / seen.step)), v = values[k], place = (value: number) => y + high - Math.min(1, value / top) * high;
      g.fillStyle = (over ? v > limit : v < limit) ? '#ff5c5c' : '#dce7f7'; g.fillText(`${v.toFixed(2)} ${unit}`, 8, y + 23);
      g.strokeStyle = '#22304a'; g.lineWidth = 1; g.beginPath(); g.moveTo(74, y + high); g.lineTo(r.width - 10, y + high); g.stroke();
      g.strokeStyle = '#ff5c5c'; g.setLineDash([4, 4]); g.beginPath(); g.moveTo(74, place(limit)); g.lineTo(r.width - 10, place(limit)); g.stroke(); g.setLineDash([]);
      g.strokeStyle = tint; g.lineWidth = 2; g.beginPath(); values.forEach((value, i) => { if (i * seen.step <= seen.duration) g.lineTo(x(i * seen.step), place(value)); }); g.stroke();
    };
    const each = Math.max(18, (r.height - 60) / 2);
    chart(48, each, seen.nearest, 1.2, SAFE, false, tr('swarm.show.gap'), '#5aa9ff', 'm');
    chart(54 + each, each, seen.fastest, 3.3, 3, true, tr('swarm.show.speed'), '#b48cff', 'm/s');
    if (now !== null) { g.strokeStyle = this.cursor !== null ? '#ffffff' : '#60ff96'; g.lineWidth = 2; g.beginPath(); g.moveTo(x(now), 2); g.lineTo(x(now), r.height - 2); g.stroke(); }
  }
}
