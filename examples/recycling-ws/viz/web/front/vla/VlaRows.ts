// What the VLA panel and the recycling panel say about a VLA server alike: picking or not · the server · its model · the last pick · requests · the reply
//   vla_pilot (engine/nodes/vla/vla_pilot.hpp, server ml/vla/serve_smolvla.py) 가 정책 파일의 서버마다 3 s 마다 /health 로 잰 것: 브라우저는 서버에 직접 붙지 않는다
import { say, t } from 'srf-viz/i18n';
import { elementOf, setLevel } from 'srf-viz/util';
import { field } from '../field.ts';

export interface Server { url?: string; name?: string; model?: string; models?: string[]; ok: boolean; error?: string; at: number; ms: number; loading?: string }
export interface Stats { requests: number; responses: number; mean_ms: number }
/** vla_pilot/status */
export interface VlaStatus {
  state: string; task?: string; steps?: number; requests?: number; mean_ms?: number;
  /** the model the robot has in model.json */
  model?: string;
  req_at: number; req_ms: number; res_body?: string; stats?: Stats; servers?: Record<string, Server>;
  last?: { ok: boolean; reason: string; task: string; steps: number; requests: number; mean_ms: number; detail?: string };
}
export type VlaHost = {
  subscribe(name: 'vla_pilot/status', callback: (message: SrfViz.Messages[2]) => void): () => void;
  callService(name: 'vla_pilot/model', request: Record<string, string>): Promise<{ ok: boolean; error?: string; loading?: string }>;
} & SrfViz.Host;
export interface VlaOptions {
  /** the server to show, null = none */
  url(): string | null;
  /** the line while nothing is picked */
  idle(): [text: SrfViz.Said, level: string];
  /** that server is not used: it may be away without being red */
  off(): boolean;
}

export const vlaFields = () => `
  <style>.vla-reply { width: 100%; resize: vertical; font-family: monospace; font-size: 11px; white-space: pre; box-sizing: border-box; }</style>
  ${field('vla-state', 'VLA')}
  ${field('vla-server', t('recycling-ws.vla.vla_server'))}
  ${field('', t('recycling-ws.vla.vla_model'), '-<select class="vla-model"></select>')}
  ${field('vla-last', t('recycling-ws.vla.vla_last'))}
  ${field('vla-request', t('recycling-ws.vla.vla_request'))}
  ${field('vla-stats', t('recycling-ws.vla.vla_stats'))}
  ${field('', t('recycling-ws.vla.vla_response'), '<textarea class="vla-reply" readonly rows="3" spellcheck="false"></textarea>')}`;

const REASONS: Record<string, SrfViz.Said> = {
  done: t('recycling-ws.vla.end_signal'), timeout: t('recycling-ws.vla.timed_out'), server: t('recycling-ws.vla.server_error'),
  camera: t('recycling-ws.vla.no_camera'), cancel: t('recycling-ws.manipulator.cancel'),
};
const time = (at: number) => new Date(at).toLocaleTimeString('ko-KR', { hour12: false });
export const hostOf = (url: string) => url.replace(/^https?:\/\//, '');
export const pretty = (text: string) => { try { return JSON.stringify(JSON.parse(text), null, 1); } catch { return text; } };
export const statsText = (s?: Stats) => (s ? t((tr) => `${tr('recycling-ws.rows.requests')} ${s.requests} · ${tr('recycling-ws.recycle.reply')} ${s.responses} · ${tr('recycling-ws.rows.mean')} ${Math.round(s.mean_ms)} ms`) : '-');
/** at: when it was asked (the clock of the robot), ms: there and back */
export const ago = (at: number, ms: number) => (at > 0 ? t((tr) => `${time(at)} · ${tr('recycling-ws.recycle.reply')} ${Math.round(ms)} ms`) : '-');
/** Replaces the options only when they are others: an open list would close */
export function fillSelect(select: HTMLSelectElement, options: readonly (readonly [value: string, label: SrfViz.Said])[]) {
  if (select.options.length === options.length && [...select.options].every((option, i) => option.value === options[i][0])) return;
  const element = elementOf(select.ownerDocument);
  select.replaceChildren(...options.map(([value, label]) => Object.assign(element('option', '', label), { value })));
}

export class VlaRows {
  servers: Record<string, Server> = {};
  readonly model: HTMLSelectElement;
  readonly last: HTMLElement;
  readonly request: HTMLElement;
  readonly stats: HTMLElement;
  readonly reply: HTMLTextAreaElement;
  private readonly state: HTMLElement;
  private readonly server: HTMLElement;
  private running: SrfViz.Said = '';
  private saved = '';

  /** root holds vlaFields() */
  constructor(root: ParentNode, host: VlaHost, private readonly options: VlaOptions) {
    const find = <E extends HTMLElement>(name: string) => root.querySelector<E>(`.vla-${name}`)!;
    this.model = find('model');
    this.last = find('last');
    this.request = find('request');
    this.stats = find('stats');
    this.reply = find('reply');
    this.state = find('state');
    this.server = find('server');
    say(this.model, t('recycling-ws.vla.checkpoint_the_vla_server_uses_artifacts_ml_vla_runs_run_che'), 'title');
    this.model.addEventListener('change', async () => {
      const url = options.url();
      if (!url) return;
      try {
        const { ok, loading, error } = await host.callService('vla_pilot/model', { url, name: this.model.value });
        host.toast(ok ? t((tr) => `${tr('recycling-ws.vla.vla_model')} → ${loading} ${tr('recycling-ws.vla.loading')}`) : t((tr) => `${tr('recycling-ws.vla.vla_model_failed')}: ${error || '?'}`));
      } catch (error) {
        host.toast(t((tr) => `${tr('recycling-ws.vla.vla_model_failed')}: ${(error as Error).message}`));
      }
    });
  }

  /** vla_pilot/status */
  hear(data: string) {
    try { this.show(JSON.parse(data)); } catch { /* not JSON */ }
  }

  private show(status: VlaStatus) {
    const { last } = status;
    this.saved = status.model || '';
    setLevel(this.request, ago(status.req_at, status.req_ms));
    if (status.res_body) this.reply.value = this.actions(status.res_body);
    setLevel(this.stats, statsText(status.stats), status.stats && status.stats.requests > status.stats.responses ? 'warn' : '');
    this.servers = status.servers && typeof status.servers === 'object' ? status.servers : {};
    const did = (tr: (text: SrfViz.Said) => string, { task, steps, requests, mean_ms }: Pick<VlaStatus, 'task' | 'steps' | 'requests' | 'mean_ms'>) =>
      `"${task}" · ${tr('recycling-ws.vla.action')} ${steps} ${tr('recycling-ws.vla.cells_requests')} ${requests} ${tr('recycling-ws.vla.no')} · ${Math.round(mean_ms!)} ms`;
    this.running = status.state === 'running' ? t((tr) => `${tr('recycling-ws.vla.picking')} · ${did(tr, status)}`) : '';
    this.refresh();
    if (last && typeof last === 'object') setLevel(this.last, t((tr) => `${tr(REASONS[last.reason] ?? last.reason)} · ${did(tr, last)}${last.detail ? ` · ${last.detail}` : ''}`), last.ok ? 'ok' : 'bad');
  }

  /** 행동 50 개를 한 줄씩: [v, w, j1~4, grip, done] */
  private actions(body: string) {
    try {
      const { actions, ms } = JSON.parse(body);
      if (Array.isArray(actions)) return `// ${actions.length} 개 [v, w, j1, j2, j3, j4, grip, done] · 추론 ${ms} ms\n${actions.map((action: number[], i) => `${String(i).padStart(2)}: [${action.join(', ')}]`).join('\n')}`;
    } catch { /* as it came */ }
    return pretty(body);
  }

  refresh() {
    const { model, options } = this;
    if (this.running) setLevel(this.state, this.running, 'warn');
    else setLevel(this.state, ...options.idle());
    const url = options.url();
    if (!url) return setLevel(this.server, '-');
    let base = '';
    try { base = new URL(url).origin; } catch { return setLevel(this.server, t((tr) => `${tr('recycling-ws.vla.address_looks_wrong')}: ${url}`), 'bad'); }
    const server = this.servers[base];
    if (!server) return setLevel(this.server, t((tr) => `${hostOf(base)} · ${tr('recycling-ws.vla.not_measured_yet')}`));
    const { ok, error, loading, at } = server, away = !ok && options.off();
    const measured = at > 0 ? ` · ${time(at)} ${Math.round(server.ms)} ms` : '';
    setLevel(this.server, t((tr) => (ok ? `${tr('recycling-ws.rows.connected')} · ${server.name || server.model || '-'} @ ${hostOf(server.url || '')}${measured}` : `${tr('recycling-ws.rows.disconnected')} · ${hostOf(server.url || '')} (${error || '?'})${measured}`)
      + (loading ? ` · ${loading} ${tr('recycling-ws.vla.loading')}` : ok && error ? ` · ${tr('recycling-ws.vla.change_failed')}: ${error}` : '')), loading ? 'warn' : away ? '' : ok && !error ? 'ok' : 'bad');
    const names = Array.isArray(server.models) ? server.models : [];
    const want = names.includes(this.saved) ? this.saved : server.name ?? '';  // 저장된 모델 — 서버가 마지막에 올린 것 (server.name) 이 아니라
    if (model.ownerDocument.activeElement !== model && (model.options.length !== names.length || model.value !== want)) {
      const element = elementOf(model.ownerDocument);
      model.replaceChildren(...names.map((name) => Object.assign(element('option', '', name), { value: name })));
      model.value = want;
    }
  }
}
