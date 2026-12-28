// <recycling-recycle>: start · stop · stop and drive back, the mission policy, what a failed VLA pick does, and what the mission says (mission_manager, engine/nodes/mission/mission_manager_node.hpp, docs/mission.md)
//   물체 검출은 PC 의 object-detector 가 한다. 브라우저는 srf action 을 직접 못 부르므로 viz-web RPC (recycle/start|stop) 를 거친다
import { elementDefine, eventChangeDelegateLight, eventClickDelegateLight, onConnectedAfter, onConnectedBody, query } from '@dooboostore/simple-web-component';
import { say, t } from 'srf-viz/i18n';
import { setLevel } from 'srf-viz/util';
import { field } from './field.ts';
import { vlaFields, VlaRows, type VlaHost } from './VlaRows.ts';

interface Policy { name: string; vla: boolean; url?: string; /** a failed VLA pick is tried again by the script */ fallback: boolean }
export type RecycleHost = {
  onTopic(name: 'recycle/status', callback: (message: SrfViz.Messages[2]) => void): () => void;
  rpc(method: 'recycle/start', params: { text: string }): Promise<{ accepted: boolean; error?: string }>;
  rpc(method: 'recycle/stop', params: object): Promise<{ success: boolean; message?: string }>;
  rpc(method: 'recycle/policies', params: object): Promise<{ policies?: Policy[]; default: string }>;
} & VlaHost;

export interface Recycle extends HTMLElement { host: RecycleHost }

const STATE: Record<string, [SrfViz.Said, string]> = {
  idle: [t('recycling-ws.recycle.idle'), ''], running: [t('recycling-ws.recycle.running'), 'warn'], done: [t('recycling-ws.mission.done'), 'ok'],
  failed: [t('recycling-ws.mission.failed'), 'bad'], stopped: [t('recycling-ws.recycle.stopped'), 'warn'],
};

export default (w: Window) => {
  const tagName = 'recycling-recycle';
  if (w.customElements.get(tagName)) return tagName;

  @elementDefine(tagName, { window: w })
  class RecycleImpl extends w.HTMLElement implements Recycle {
    host!: RecycleHost;
    @query('.go') private go!: HTMLButtonElement;
    @query('.stop') private stop!: HTMLButtonElement;
    @query('.back') private back!: HTMLButtonElement;
    @query('.policy') private policy!: HTMLSelectElement;
    @query('.fallback') private fallback!: HTMLSelectElement;
    @query('.reply') private reply!: HTMLElement;
    @query('.state') private state!: HTMLElement;
    @query('.details') private details!: HTMLElement;
    private vla!: VlaRows;
    private policies: Policy[] = [];

    @onConnectedBody
    render() {
      return `
        <style>
          recycling-recycle { display: contents; }
          recycling-recycle .btn-row > button { white-space: nowrap; flex: 1 0 auto; }
        </style>
        <div class="btn-row">
          <button type="button" class="go primary">${t('recycling-ws.recycle.recycling')}</button>
          <button type="button" class="stop danger">${t('recycling-ws.mission.stop')}</button>
          <button type="button" class="back">${t('recycling-ws.recycle.stop_and_go_back_to_start')}</button>
        </div>
        ${field('', t('recycling-ws.recycle.mission_policy'), '-<select class="policy"></select>')}
        ${field('', t('recycling-ws.recycle.on_vla_failure'), '-<select class="fallback"></select>')}
        ${field('reply', t('recycling-ws.recycle.reply'))}
        ${field('state', t('recycling-ws.recycle.status'))}
        ${field('details', t('recycling-ws.recycle.details'))}
        ${vlaFields()}
      `;
    }

    @onConnectedAfter
    start() {
      say(this.go, t('recycling-ws.recycle.recycle_in_each_cell_go_to_the_nearest_shape_marker_first_ch'), 'title');
      say(this.stop, t('recycling-ws.recycle.stop_the_running_mission_stops_where_it_is'), 'title');
      say(this.back, t('recycling-ws.recycle.stop_the_running_mission_and_go_to_the_start_spot_robot_home'), 'title');
      say(this.policy, t('recycling-ws.recycle.mission_policy_file_for_the_recycling_command_artifacts_srf'), 'title');
      say(this.fallback, t('recycling-ws.recycle.if_vla_fails_to_pick_retry_with_script_pick_from_lock_on_or'), 'title');
      // 열 때마다 정책대로 (브라우저에 기억하지 않는다 — 사용자 2026-12-09)
      this.fallback.replaceChildren(...Object.entries({ policy: 'as_the_policy_says', on: 'script_pick_fallback', off: 'hand_over' }).map(([value, key]) => say(new Option('', value), t(`recycling-ws.recycle.${key}`))));
      this.vla = new VlaRows(this, this.host, {
        url: () => this.chosen?.url || null,
        off: () => !this.chosen?.vla,
        idle: () => {
          const { chosen, fallback } = this;
          if (!chosen) return ['-', ''];
          const script = fallback.value === 'policy' ? chosen.fallback : fallback.value === 'on';
          return chosen.vla ? [t((tr) => `${tr('recycling-ws.recycle.on_policy')} ${chosen.name} · ${tr('recycling-ws.recycle.if_it_fails')} ${tr(script ? 'recycling-ws.recycle.script_pick' : 'recycling-ws.recycle.hand_over')}`), 'ok']
            : [t((tr) => `${tr('recycling-ws.recycle.off_policy')} ${chosen.name} — ${tr('recycling-ws.recycle.script_pick_2')}`), ''];
        },
      });
      setInterval(() => { if (!this.policies.length) this.loadPolicies(); }, 3000);
      this.loadPolicies();
      this.host.onTopic('recycle/status', ({ data }) => {
        let status: { state: string; command?: string; phase?: string; target?: string; detail?: string };
        try { status = JSON.parse(data); } catch { return; }
        const [text, level] = STATE[status.state] ?? [status.state, ''];
        const phase = status.phase ? ` · [${status.phase}${status.target ? ` ${status.target}` : ''}]` : '';  // search 이동 · 탐색 · 대상 이동 · lockon 접근 · pick · picked · bin 이동 · bin 접근 · place · 귀환
        setLevel(this.state, t((tr) => `${tr(text)}${status.command ? ` · ${status.command}` : ''}${phase}`), level);
        setLevel(this.details, status.detail || '-');
      });
    }

    private get chosen() { return this.policies.find(({ name }) => name === this.policy.value); }

    // artifacts/srf_recycling_ws/configs/policy/mission/*.yaml: 로봇이 recycle/policies 로 알려 준다
    private async loadPolicies() {
      const reply = await this.host.rpc('recycle/policies', {}).catch(() => null);  // 로봇이 아직 안 붙었다 — 다음에 다시
      if (!Array.isArray(reply?.policies)) return;
      this.policies = reply.policies;
      const keep = this.policy.value || reply.default;
      this.policy.replaceChildren(...reply.policies.map(({ name, vla }) => say(new Option('', name), t((tr) => `${name}${vla ? ' (VLA)' : ''}${name === reply.default ? ` · ${tr('recycling-ws.recycle.start_policy')}` : ''}`))));
      this.policy.value = this.policies.some(({ name }) => name === keep) ? keep : reply.default;
      this.vla.refresh();
    }

    @eventChangeDelegateLight('.policy, .fallback')
    onChoice() { this.vla.refresh(); }

    @eventClickDelegateLight('.go')
    onGo() { this.send('분리수거해'); }

    @eventClickDelegateLight('.back')
    onBack() { this.send('중지하고 처음위치로'); }

    @eventClickDelegateLight('.stop')
    async onStop() {
      try {
        const { success, message } = await this.host.rpc('recycle/stop', {});
        setLevel(this.reply, success ? t('recycling-ws.recycle.stop_request') : t((tr) => `${tr('recycling-ws.mission.stop')}: ${message}`), success ? 'warn' : 'bad');
      } catch (error) {
        this.gone(error);
      }
    }

    private gone(error: unknown) { setLevel(this.reply, t((tr) => `${tr('recycling-ws.recycle.rpc_failed')}: ${(error as Error).message}`), 'bad'); }

    // 명령 문장에 " policy=이름 fallback=on|off" 를 붙인다 (mission_manager run)
    private async send(command: string) {
      const { chosen, fallback } = this;
      const text = `${command}${chosen ? ` policy=${chosen.name}` : ''}${chosen?.vla && fallback.value !== 'policy' ? ` fallback=${fallback.value}` : ''}`;
      setLevel(this.reply, t((tr) => `${tr('recycling-ws.mission.sending')}: ${text}`), 'warn');
      try {
        const { accepted, error } = await this.host.rpc('recycle/start', { text });
        setLevel(this.reply, accepted ? t((tr) => `${tr('recycling-ws.recycle.accepted')}: ${text}`) : t((tr) => `${tr('recycling-ws.mission.refused')}: ${error || tr('recycling-ws.mission.unknown')}`), accepted ? 'ok' : 'bad');
      } catch (error) {
        this.gone(error);
      }
    }
  }

  return tagName;
};
