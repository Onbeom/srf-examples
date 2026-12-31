import { say, t, tr } from 'srf-viz/i18n';
import { button, elementOf } from 'srf-viz/util';
import { percent, type Fleet } from '../fleet/Fleet.ts';
import type { Show } from '../show/Show.ts';

/** 오른쪽의 명령 쪽: 고른 드론이 어떤가, 묶음, 고른 것이 있어야 눌리는 단추 */
export class OrdersPage {
  private readonly needs: HTMLButtonElement[];
  private readonly title: HTMLElement;
  private readonly facts: HTMLElement;
  private readonly groups: HTMLElement;
  private shown = '';

  constructor(page: HTMLElement, private readonly fleet: Fleet, private readonly show: Show) {
    this.needs = [...page.querySelectorAll<HTMLButtonElement>('[data-needs]')];
    this.title = page.querySelector<HTMLElement>('.selection')!;
    this.facts = page.querySelector<HTMLElement>('.sw-facts')!;
    this.groups = page.querySelector<HTMLElement>('.groups')!;
    for (const one of this.needs) say(one, t(`swarm.order.${one.dataset.press}`), 'title');
  }

  draw() {
    const { fleet } = this, element = elementOf(this.facts.ownerDocument), names = fleet.chosen(), n = names.length;
    for (const b of this.needs) b.disabled = !n;
    this.title.textContent = n === 1 ? names[0] : tr('swarm.card.selected', n);
    const list = names.map((name) => fleet.drones.get(name)!), metre = (p: number[] | null) => (p ? p.map((v) => v.toFixed(1)).join(', ') : '–'), one = list[0];
    const pairs: [string, string | HTMLElement][] = !n ? [[tr('swarm.facts.none'), '']] : n === 1
      ? [[tr('swarm.facts.state'), fleet.why(names[0], one)[1]], [tr('swarm.facts.leader'), one.leader || '–'], [tr('swarm.facts.place'), metre(one.p)], [tr('swarm.facts.goal'), metre(one.goal)], [tr('swarm.facts.home'), metre(one.home)], [tr('swarm.facts.speed'), `${one.v.toFixed(1)} m/s`], [tr('swarm.facts.error'), `${(one.error * 100).toFixed(0)} cm`], [tr('swarm.facts.age'), `${(one.age * 1000).toFixed(0)} ms`], [tr('swarm.facts.battery'), one.battery === null ? tr('swarm.facts.unknown') : `${percent(one.battery)} · ${one.voltage?.toFixed(1)} V`], [tr('swarm.facts.light'), this.lamp(one.led)], [tr('swarm.facts.asked'), this.lamp(one.asked)]]
      : [[tr('swarm.facts.leader'), [...new Set(list.map((d) => d.leader || '–'))].join(', ')], [tr('swarm.facts.middle'), metre(fleet.middle(names))], [tr('swarm.facts.height'), `${Math.min(...list.map((d) => d.p[2])).toFixed(1)} – ${Math.max(...list.map((d) => d.p[2])).toFixed(1)} m`], [tr('swarm.facts.error'), `${(Math.max(...list.map((d) => d.error)) * 100).toFixed(0)} cm`]];
    const doing = this.show.flights.filter((p) => p.units.some((u) => fleet.selected.has(u)));
    if (n) pairs.push([tr('swarm.facts.doing'), doing.length ? doing.map((p) => (p.waiting ? tr('swarm.show.is_waiting') : p.paused ? tr('swarm.show.is_paused') : p.freeze ? tr('swarm.facts.held') : tr('swarm.facts.scenes', p.scenes.length))).join(', ') : '–']);
    this.facts.replaceChildren(...pairs.flatMap(([a, b]) => [element('span', 'sw-dim', a), typeof b === 'string' ? element('span', '', b) : b]));
    this.drawGroups();
  }

  private drawGroups() {
    const { fleet, groups } = this, key = JSON.stringify(fleet.groups);
    if (key === this.shown) return;
    this.shown = key; groups.replaceChildren();
    for (const [k, g] of Object.entries(fleet.groups)) button(groups, `${k} · ${g.length}`, () => fleet.pick(g));
    if (!groups.childElementCount) groups.append(elementOf(groups.ownerDocument)('span', 'sw-dim', t('swarm.view.help_groups')));
  }
  private lamp(c: number[] | null) {
    if (!c) return tr('swarm.facts.unknown');
    const hex = `#${c.map((v) => Math.round(v * 255).toString(16).padStart(2, '0')).join('')}`, box = elementOf(this.facts.ownerDocument)('span', 'sw-lamp', hex);
    box.style.setProperty('--lamp', hex);
    return box;
  }
}
