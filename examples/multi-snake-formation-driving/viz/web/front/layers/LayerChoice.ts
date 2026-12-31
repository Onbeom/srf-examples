import { t, type Said } from 'srf-viz/i18n';
import type { FormationHost } from '../FormationHost.ts';
import { scanColorOf, type Robot } from '../types.ts';
import { Costmaps } from './Costmaps.ts';

const nameOf = (origin: string) => origin.split('#')[0];

/** Which layer of which robot is drawn. It stays in the address */
export class LayerChoice {
  readonly titles: Record<string, Said> = { scan: t('srf-viz.common.scan'), ...Object.fromEntries(Costmaps.NAMES.map((name) => [name, t(`srf-nav.navigation.${name}`)])) };
  /** "<robot>.<layer>" */
  readonly on: Set<string>;
  private readonly atFirst: boolean;  // nothing was chosen: the scans are on
  private readonly known = new Set<string>();
  private readonly placed = new Set<string>();
  private readonly colorOfName = new Map<string, string>();
  /** every robot, as in the panel */
  robots: string[] = [];

  constructor(private readonly host: FormationHost) {
    const chosen = host.router.getSearchParams().getAll('formation.layers');
    this.on = new Set(chosen);
    this.atFirst = !chosen.length;
  }

  /** of the scans, one for each of the robots */
  get colors() { return this.robots.map((name) => this.colorOfName.get(name)!); }
  colorOf(origin: string) { return this.colorOfName.get(nameOf(origin))!; }

  follow(robots: Robot[]) {
    this.placed.clear();
    const sorted = robots.toSorted((a, b) => a.name.localeCompare(b.name));
    for (const [i, { name, home, number }] of sorted.entries()) {
      if (home) this.placed.add(name);
      this.colorOfName.set(name, scanColorOf(number, i));
      if (!this.known.has(name) && this.atFirst) this.on.add(`${name}.scan`);
      this.known.add(name);
    }
    this.robots = sorted.map(({ name }) => name);
  }

  /** The Apps whose layer is drawn. Without an initial pose a robot does not know where it is, and what it sees would be drawn at a wrong place */
  seen(layer: string) { return this.host.apps().map(({ origin }) => origin).filter((origin) => this.placed.has(nameOf(origin)) && this.on.has(`${nameOf(origin)}.${layer}`)); }

  keep() { this.host.router.replaceUpsertSearchParam({ 'formation.layers': [...this.on] }); }
}
