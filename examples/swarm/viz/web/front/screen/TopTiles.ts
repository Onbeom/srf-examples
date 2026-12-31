import { say, t, tr } from 'srf-viz/i18n';
import { elementOf } from 'srf-viz/util';
import { EMPTY, LOW, TOUCH, percent, type Fleet } from '../fleet/Fleet.ts';
import { LEADER_COLORS, leaderColor } from '../fleet/leader_color.ts';
import { SAFE } from '../show/Check.ts';

/** 위의 숫자들: 조장마다 하나, 그리고 떼 전체 */
export class TopTiles {
  private readonly squads = new Set<string>();

  constructor(private readonly top: HTMLElement, private readonly fleet: Fleet) {}

  draw() {
    const { fleet } = this, all = [...fleet.drones], alive = fleet.alive();
    for (const name of new Set([...Object.keys(LEADER_COLORS), ...fleet.leaders.keys()])) {
      if (!this.squads.has(name)) this.add(name);
      const lives = alive.includes(name);
      this.set(name, lives ? tr('swarm.top.leader', all.filter(([, d]) => d.leader === name).length) : tr('swarm.top.leader_gone'), lives ? 0 : 2);
    }
    const levels = all.map(([n, d]) => fleet.level(n, d)), bad = levels.filter((level) => level === 2).length, late = levels.filter((level) => level === 1).length;
    this.set('ready', `${all.length - bad - late} / ${all.length}`, bad ? 2 : late ? 1 : 0);
    this.set('gap', fleet.gap < 99 ? `${fleet.gap.toFixed(2)} m` : '–', fleet.gap < TOUCH ? 2 : fleet.gap < SAFE ? 1 : 0);
    const cells = all.map(([, d]) => d.battery).filter((v) => v !== null), least = cells.length ? Math.min(...cells) : null;
    this.set('battery', percent(least), least === null ? 1 : least < EMPTY ? 2 : least < LOW ? 1 : 0);
    const error = Math.max(0, ...all.map(([, d]) => d.error)), age = Math.max(0, ...all.map(([, d]) => d.age));
    this.set('error', `${(error * 100).toFixed(0)} cm`, error > .5 ? 1 : 0);
    this.set('age', `${(age * 1000).toFixed(0)} ms`, age > 1 ? 2 : age > .5 ? 1 : 0);
  }

  private add(name: string) {
    this.squads.add(name);
    const element = elementOf(this.top.ownerDocument), box = element('div', 'sw-tile leader');
    box.dataset.tile = name;
    box.append(element('small', '', name), element('b', 'sw-num', '–'));
    box.style.setProperty('--who', leaderColor(name));
    say(box, t('swarm.top.leader_click'), 'title');
    box.addEventListener('click', () => this.fleet.pickSquad(name));
    this.top.insertBefore(box, this.top.querySelector('[data-tile="ready"]'));
  }
  private set(name: string, text: string, level: number) {
    const box = this.top.querySelector<HTMLElement>(`[data-tile="${CSS.escape(name)}"]`)!, value = box.querySelector('b')!;
    if (value.textContent !== text) value.textContent = text;
    box.dataset.level = String(level);
  }
}
