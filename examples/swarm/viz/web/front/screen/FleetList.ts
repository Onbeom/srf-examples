import { say, t } from 'srf-viz/i18n';
import { elementOf } from 'srf-viz/util';
import { percent, type Fleet } from '../fleet/Fleet.ts';
import { leaderColor } from '../fleet/leader_color.ts';

const LEVELS = ['✓', '!', '✕'];

/** 왼쪽: 드론마다의 상태, 나쁜 것이 위. 찾기 (3, 1-12, g2, leader1 을 쉼표로: Enter 로 고른다) 와 거르기 */
export class FleetList {
  readonly press: Record<string, () => void>;
  private readonly find: HTMLInputElement;
  private readonly rows: HTMLElement;
  private readonly lines = new Map<string, HTMLElement>();
  private least = 0;
  private last = '';

  constructor(left: HTMLElement, private readonly fleet: Fleet) {
    const find = this.find = left.querySelector<HTMLInputElement>('.sw-find input')!, filter = left.querySelector('.sw-filter')!;
    this.rows = left.querySelector<HTMLElement>('.sw-rows')!;
    say(find, t('swarm.fleet.find'), 'placeholder'); say(find, t('swarm.fleet.find_tip'), 'title');
    find.addEventListener('keydown', (e) => { if (e.key === 'Enter') fleet.pick(this.match(), e.shiftKey), find.value = '', find.blur(); if (e.key === 'Escape') find.value = '', find.blur(); });
    this.press = Object.fromEntries([0, 1, 2].map((i) => [`least-${i}`, () => { this.least = i; [...filter.children].forEach((one, k) => one.classList.toggle('on', k === i)); }]));
  }
  focus() { this.find.focus(); }

  draw() {
    const { fleet, find, rows, lines } = this, only = find.value.trim() ? new Set(this.match()) : null;
    const list = [...fleet.drones].map(([name, d]) => ({ name, d, w: fleet.why(name, d) })).filter((o) => o.w[0] >= this.least && (!only || only.has(o.name) || o.w[0] === 2)).sort((a, b) => b.w[0] - a.w[0] || a.name.localeCompare(b.name));
    for (const { name, d, w } of list) {
      const row = lines.get(name) ?? this.add(name), { children } = row;
      row.dataset.level = String(w[0]); row.classList.toggle('picked', fleet.selected.has(name)); row.style.setProperty('--who', leaderColor(d.leader));
      [LEVELS[w[0]], name.replace(/^\D+/, ''), w[1], d.p[2].toFixed(1), d.v.toFixed(1), (d.error * 100).toFixed(0), percent(d.battery)].forEach((text, i) => { if (children[i].textContent !== text) children[i].textContent = text; });
    }
    const wanted = list.map((o) => lines.get(o.name)!);
    if (wanted.length !== rows.children.length || wanted.some((row, i) => rows.children[i] !== row)) rows.replaceChildren(...wanted);
  }

  private match() {
    const { fleet } = this, words = this.find.value.toLowerCase().split(/[\s,]+/).filter(Boolean);
    return [...fleet.drones].filter(([name, d]) => words.some((w) => { const span = /^(\d+)(?:-(\d+))?$/.exec(w), n = Number(name.replace(/^\D+/, '')), group = /^g([1-9])$/.exec(w); return span ? n >= +span[1] && n <= +(span[2] || span[1]) : group ? fleet.groups[group[1]]?.includes(name) : name.includes(w) || d.leader === w; })).map(([name]) => name);
  }
  private add(name: string) {
    const { fleet } = this, element = elementOf(this.rows.ownerDocument), row = element('div', 'sw-row');
    row.append(element('i'), ...Array.from({ length: 6 }, () => element('span', 'sw-num')));
    row.addEventListener('click', (e) => this.choose(name, e));
    row.addEventListener('pointerenter', () => { fleet.hover = name; }); row.addEventListener('pointerleave', () => { fleet.hover = ''; });
    row.dataset.name = name; this.lines.set(name, row);
    return row;
  }
  // Shift: 앞서 누른 줄부터 여기까지 · Ctrl: 하나씩 더하고 뺀다
  private choose(name: string, e: MouseEvent) {
    const { fleet, last } = this;
    if (e.shiftKey && last) { const names = ([...this.rows.children] as HTMLElement[]).map((r) => r.dataset.name!), [a, b] = [names.indexOf(last), names.indexOf(name)].sort((x, y) => x - y); fleet.pick(names.slice(Math.max(0, a), b + 1), true); }
    else if (e.ctrlKey || e.metaKey) { if (!fleet.selected.delete(name)) fleet.selected.add(name); }
    else fleet.pick([name]);
    this.last = name;
  }
}
