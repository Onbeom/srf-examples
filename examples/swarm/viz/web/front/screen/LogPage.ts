import { t, tr } from 'srf-viz/i18n';
import { button, elementOf } from 'srf-viz/util';
import type { Fleet } from '../fleet/Fleet.ts';
import { listen } from '../listen.ts';
import type { SwarmHost } from '../SwarmHost.ts';

const MOST = 200;  // 줄
interface Told { kind: string; count?: number; text?: string; leader: string; level: string }

/** 기록: 조장이 한 말, 화면이 본 것, 보낸 명령 (JSON 까지) */
export class LogPage {
  private bad = '';

  constructor(private readonly host: SwarmHost, private readonly logs: HTMLElement, private readonly fleet: Fleet) { listen<Told>(host, 'swarm/events', (told) => this.hear(told)); }

  add(level: number, text: string, detail?: object | null, names?: string[]) {
    const { host, logs } = this, element = elementOf(logs.ownerDocument), row = element('details'), head = element('summary');
    row.dataset.level = String(level);
    head.append(element('time', '', new Date().toTimeString().slice(0, 8)), text);
    row.append(head);
    if (names?.length) button(row, t('swarm.log.select', names.length), () => this.fleet.pick(names));
    if (detail) {
      const copy = host.window.navigator.clipboard, body = JSON.stringify(detail);
      row.append(element('pre', '', body.length > 4000 ? `${body.slice(0, 4000)} …` : body));
      if (copy) button(row, t('swarm.log.copy'), () => copy.writeText(body).then(() => host.toast(t('swarm.log.copied'), 1500, true)));
    }
    logs.prepend(row);
    while (logs.childNodes.length > MOST) logs.lastChild!.remove();
  }
  /** 0.2 초마다: 나쁜 드론이 달라졌으면 한 줄 */
  watch() {
    const { fleet } = this, worst = [...fleet.drones].filter(([n, d]) => fleet.level(n, d) === 2), key = [...new Set(worst.map(([n, d]) => fleet.why(n, d)[1]))].join(', ');
    if (key === this.bad) return;
    this.bad = key;
    if (key) this.add(2, tr('swarm.log.trouble', worst.length, key), null, worst.map(([n]) => n)); else this.add(0, tr('swarm.log.all_well'));
  }

  private hear(told: Told) {
    const n = Number(told.count) || 0, text = ({ taken: tr('swarm.event.taken', n), refused: tr('swarm.event.refused'), paused: tr('swarm.event.paused'), resumed: tr('swarm.event.resumed'), took_over: tr('swarm.event.took_over', n), joined: tr('swarm.event.joined', n), left: tr('swarm.event.left', n), waiting: tr('swarm.event.waiting', n) } as Record<string, string>)[told.kind] || String(told.text);
    this.add(({ info: 0, warn: 1, error: 2 } as Record<string, number>)[told.level] ?? 1, `${told.leader} · ${text}${told.kind === 'refused' ? `: ${told.text}` : ''}`);
    if (told.level === 'error') this.host.toast(`${text}: ${told.text}`);
  }
}
