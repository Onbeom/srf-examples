// <recycling-ws-vla>: which server picks (the script, a VLA server or a cloude-ai server), its model or provider, and what vla_pilot says of it
//   서버 = 집기 방식 (사용자 2026-12-11): 스크립트 · VLA 서버 (정책 파일의 pick.vla.url) · <ip:port>-cloude-ai (tools/cloude/cloude_ai_server.py)
//   VLA 서버면 아래에 VLA 모델, cloude-ai 면 모델 대신 제공자 (모델은 tools/cloude/.env 의 <PROVIDER>_VLA_MODEL, 글로만 보인다)
//   고르면 로봇 model.json 에 남는다 (planner.mode · vla.url · planner.url) — 다시 켜도 그대로, 줍기 · 분리수거가 그것으로 (명령의 vla · planner 가 이긴다)
import { elementDefine, eventChangeDelegateLight, onConnectedAfter, onConnectedBody, query } from '@dooboostore/simple-web-component';
import { say, t } from 'srf-viz/i18n';
import { setLevel } from 'srf-viz/util';
import { field } from '../field.ts';
import { ago, fillSelect, hostOf, pretty, statsText, vlaFields, VlaRows, type Stats, type VlaHost, type VlaStatus } from './VlaRows.ts';

/** /health of a cloude-ai server. The server counts its requests itself, since it was started */
interface Ai {
  ok: boolean; ms: number; error?: string; stats?: Stats;
  models?: Record<string, { vla?: string } | null>;
  last?: { at: number; ms: number; provider: string; use: string; model: string; status: number; in_tokens?: number; out_tokens?: number; text?: string; error?: string };
}
interface Planner { mode?: string; /** <base>/<provider>/vla */ chosen?: string; servers?: Record<string, Ai> }

export interface Vla extends HTMLElement {
  host: VlaHost;
  /** vla_pilot/status */
  hear(data: string): void;
}

export default (w: SrfViz.Host['window']) => {
  const tagName = 'recycling-ws-vla';
  if (w.customElements.get(tagName)) return tagName;

  @elementDefine(tagName, { window: w })
  class VlaImpl extends w.HTMLElement implements Vla {
    host!: VlaHost;
    @query('.server') private server!: HTMLSelectElement;
    @query('.provider') private provider!: HTMLSelectElement;
    @query('.provider-model') private providerModel!: HTMLElement;
    private rows: VlaRows | null = null;
    private heard = '';
    private planner: Planner = {};
    private pending = '';  // 막 고른 제공자 — 로봇 model.json 이 그것이 될 때까지

    @onConnectedBody
    render() {
      return `
        <style>
          recycling-ws-vla { display: contents; }
          recycling-ws-vla .provider-model { margin-left: 8px; }
        </style>
        ${field('', t('recycling-ws.vla.server'), '-<select class="server"></select>')}
        ${vlaFields()}
        ${field('', t('recycling-ws.vla.provider'), '<select class="provider"></select><span class="provider-model"></span>')}
      `;
    }

    @onConnectedAfter
    start() {
      say(this.server, t('recycling-ws.vla.pick_method_vla_server_cloude_ai_server_vla_pilot_checks_hea'), 'title');
      this.rows = new VlaRows(this, this.host, { url: () => this.chosen('vla'), idle: () => [t('recycling-ws.recycle.idle'), ''], off: () => !this.chosen('vla') });
      if (this.heard) this.hear(this.heard);
    }

    hear(data: string) {
      const { rows } = this;
      this.heard = data;
      if (!rows) return;  // the panel was not opened yet: start() shows it
      rows.hear(data);
      try { this.show(JSON.parse(data), rows); } catch { /* not JSON */ }
    }

    /** the address of the chosen server when it is of this kind */
    private chosen(kind: 'vla' | 'ai') { return this.server.value.startsWith(`${kind}|`) ? this.server.value.slice(kind.length + 1) : null; }

    /** the cloude-ai server and the provider that the robot uses */
    private get ai() {
      const [, base, provider] = (typeof this.planner.chosen === 'string' && this.planner.chosen.match(/^(.*)\/([^/]+)\/vla$/)) || [];
      return base ? { base, provider } : null;
    }

    private show(status: VlaStatus & { planner?: Planner; chosen?: string }, rows: VlaRows) {
      this.planner = status.planner && typeof status.planner === 'object' ? status.planner : {};
      const { ai } = this, { mode, servers = {} } = this.planner;
      const options: [string, SrfViz.Said][] = [['', t('recycling-ws.recycle.as_the_policy_says')], ['script', t('recycling-ws.vla.script_no_server')]];
      for (const url of Object.keys(rows.servers)) options.push([`vla|${url}`, `${hostOf(url)} · VLA`]);
      for (const base of new Set([...Object.keys(servers), ...(ai ? [ai.base] : [])])) options.push([`ai|${base}`, `${hostOf(base)}-cloude-ai`]);  // 지금은 안 닿아도 고른 것은 보인다
      let origin = '';
      try { origin = status.chosen ? new URL(status.chosen).origin : ''; } catch { /* no address */ }
      const vla = options.find(([value]) => value === `vla|${origin}`) ?? options.find(([value]) => value.startsWith('vla|'));
      if (w.document.activeElement !== this.server) {
        fillSelect(this.server, options);
        this.server.value = mode === 'vla' ? vla?.[0] ?? '' : mode === 'claude' && ai ? `ai|${ai.base}` : mode === 'script' || mode === 'claude' ? mode : '';
      }
      this.fillProviders();
      rows.refresh();
    }

    /** 고른 cloude-ai 서버의 제공자들 (키 · VLA 모델이 있는 것). 고른 값은 로봇 status 가 따라올 때까지 지킨다 */
    private fillProviders() {
      const { ai, provider } = this, rows = this.rows!, base = this.chosen('ai');
      rows.model.closest<HTMLElement>('.field')!.style.display = this.chosen('vla') ? '' : 'none';
      provider.closest<HTMLElement>('.field')!.style.display = base ? '' : 'none';
      if (!base) return;
      const { ok, ms, error, stats, last, models = {} } = this.planner.servers?.[base] ?? {} as Partial<Ai>;
      const names = Object.keys(models ?? {}).filter((name) => models[name]?.vla);
      if (this.pending && ai?.base === base && ai.provider === this.pending) this.pending = '';
      const want = this.pending || (ai?.base === base ? ai.provider : provider.value) || names[0] || '';
      if (want && !names.includes(want)) names.unshift(want);
      if (w.document.activeElement !== provider) {
        fillSelect(provider, names.map((name) => [name, name]));
        provider.value = want;
      }
      const model = models?.[provider.value]?.vla;
      say(this.providerModel, !ok ? t((tr) => `${tr('recycling-ws.vla.out_of_reach')} · ${error || '?'}`)
        : model ? `${model} · ${Math.round(ms!)} ms` : t((tr) => `${provider.value.toUpperCase().replace(/-/g, '_')}${tr('recycling-ws.vla.vla_model_not_set_tools_cloude_env')}`));
      this.providerModel.classList.toggle('bad', !ok || !model);
      const call = last?.at ? last : null;
      setLevel(rows.stats, statsText(stats), stats && stats.requests > stats.responses ? 'warn' : '');
      setLevel(rows.request, call ? t((tr) => `${call.provider}/${call.use} ${tr(ago(call.at, call.ms))}`) : '-');
      if (call) setLevel(rows.last, t((tr) => `${call.model} · ${call.status}${call.in_tokens != null ? ` · ${tr('recycling-ws.vla.tokens')} ${call.in_tokens} → ${call.out_tokens}` : ''}${call.error ? ` · ${call.error}` : ''}`), call.status === 200 ? 'ok' : 'bad');
      const reply = call ? (call.text ? pretty(call.text) : call.error || '') : '';
      if (w.document.activeElement !== rows.reply && rows.reply.value !== reply) rows.reply.value = reply;
    }

    private async save(change: Record<string, string>) {
      const { ok, error } = await this.host.callService('vla_pilot/model', change);
      if (!ok) throw new Error(error || '?');
    }

    private async saveAi() {
      const base = this.chosen('ai');
      if (!base || !this.provider.value) return;
      await this.save({ planner_url: `${base}/${this.provider.value}/vla` });
      await this.save({ pick_mode: 'claude' });
    }

    @eventChangeDelegateLight('.provider')
    async onProvider() {
      const { value } = this.provider;
      this.pending = value;
      this.fillProviders();
      try {
        await this.saveAi();
        this.host.toast(t((tr) => `${tr('recycling-ws.vla.provider')} → ${value}`));
      } catch (error) {
        this.pending = '';
        this.host.toast(t((tr) => `${tr('recycling-ws.vla.provider_change_failed')}: ${(error as Error).message}`));
      }
    }

    @eventChangeDelegateLight('.server')
    async onServer() {
      const { value, selectedOptions } = this.server, vla = this.chosen('vla'), name = selectedOptions[0]?.text || value;
      this.fillProviders();
      this.rows!.refresh();
      try {
        if (vla) {
          await this.save({ url: `${vla}/act` });
          await this.save({ pick_mode: 'vla' });
        } else if (this.chosen('ai')) await this.saveAi();
        else await this.save({ pick_mode: value });  // script · '' (정책대로)
        this.host.toast(t((tr) => `${tr('recycling-ws.vla.server')} → ${name}`));
      } catch (error) {
        this.host.toast(t((tr) => `${tr('recycling-ws.vla.server_change_failed')}: ${(error as Error).message}`));
      }
    }
  }

  return tagName;
};
