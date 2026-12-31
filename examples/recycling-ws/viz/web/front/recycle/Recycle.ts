// <recycling-ws-recycle>: start · stop · stop and drive back, the mission policy, what a failed VLA pick does, and what the mission says (mission_manager, engine/nodes/mission/mission_manager_node.hpp, docs/mission.md)
//   물체 검출은 PC 의 object-detector 가 한다. 브라우저는 srf action 을 직접 못 부르므로 viz-web RPC (recycle/start|stop) 를 거친다
import { elementDefine, eventChangeDelegateLight, eventClickDelegateLight, onConnectedAfter, onConnectedBody, query } from '@dooboostore/simple-web-component';
import { say, t } from 'srf-viz/i18n';
import { elementOf } from 'srf-viz/util';
import { field } from '../field.ts';
import { Lines } from '../Lines.ts';
import { vlaFields, VlaRows, type VlaHost } from '../vla/VlaRows.ts';
import type { RecycleMission } from './RecycleMission.ts';

export interface Policy { name: string; vla: boolean; url?: string; /** a failed VLA pick is tried again by the script */ fallback: boolean }
/** of the missions (artifacts/srf_recycling_ws/configs/policy/mission/*.yaml), and the one the robot starts with */
export interface Policies { policies: Policy[]; default: string }
interface Status { state: string; command?: string; phase?: string; target?: string; detail?: string }

export interface Recycle extends HTMLElement {
  host: VlaHost;
  mission: RecycleMission;
  tell(text: SrfViz.Said, level: string): void;
  showPolicies(policies: Policies): void;
  showStatus(status: Status): void;
  /** vla_pilot/status */
  hearVla(data: string): void;
}

const STATE: Record<string, [SrfViz.Said, string]> = {
  idle: [t('recycling-ws.recycle.idle'), ''], running: [t('recycling-ws.recycle.running'), 'warn'], done: [t('recycling-ws.mission.done'), 'ok'],
  failed: [t('recycling-ws.mission.failed'), 'bad'], stopped: [t('recycling-ws.recycle.stopped'), 'warn'],
};

export default (w: SrfViz.Host['window']) => {
  const tagName = 'recycling-ws-recycle';
  if (w.customElements.get(tagName)) return tagName;
  const element = elementOf(w.document);

  @elementDefine(tagName, { window: w })
  class RecycleImpl extends w.HTMLElement implements Recycle {
    host!: VlaHost;
    mission!: RecycleMission;
    @query('.go') private go!: HTMLButtonElement;
    @query('.stop') private stop!: HTMLButtonElement;
    @query('.back') private back!: HTMLButtonElement;
    @query('.policy') private policy!: HTMLSelectElement;
    @query('.fallback') private fallback!: HTMLSelectElement;
    private readonly lines = new Lines(this);
    private vla: VlaRows | null = null;
    private heardVla = '';
    private policies: Policies = { policies: [], default: '' };

    @onConnectedBody
    render() {
      return `
        <style>
          recycling-ws-recycle { display: contents; }
          recycling-ws-recycle .btn-row > button { white-space: nowrap; flex: 1 0 auto; }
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
      this.fallback.replaceChildren(...Object.entries({ policy: 'as_the_policy_says', on: 'script_pick_fallback', off: 'hand_over' }).map(([value, key]) => Object.assign(element('option', '', t(`recycling-ws.recycle.${key}`)), { value })));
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
      this.showPolicies(this.policies);
      this.lines.draw();
      if (this.heardVla) this.hearVla(this.heardVla);
    }

    tell(text: SrfViz.Said, level: string) { this.lines.tell('reply', text, level); }

    showStatus({ state, command, phase, target, detail }: Status) {
      const [text, level] = STATE[state] ?? [state, ''];
      const step = phase ? ` · [${phase}${target ? ` ${target}` : ''}]` : '';  // search 이동 · 탐색 · 대상 이동 · lockon 접근 · pick · picked · bin 이동 · bin 접근 · place · 귀환
      this.lines.tell('state', t((tr) => `${tr(text)}${command ? ` · ${command}` : ''}${step}`), level);
      this.lines.tell('details', detail || '-');
    }

    hearVla(data: string) {
      this.heardVla = data;
      this.vla?.hear(data);
    }

    private get chosen() { return this.policies.policies.find(({ name }) => name === this.policy.value); }

    showPolicies(policies: Policies) {
      this.policies = policies;
      const { vla, policy } = this;
      if (!vla || !policies.policies.length) return;  // not opened yet (start() shows them), or not told yet
      const keep = policy.value || policies.default;
      policy.replaceChildren(...policies.policies.map((one) => Object.assign(element('option', '', t((tr) => `${one.name}${one.vla ? ' (VLA)' : ''}${one.name === policies.default ? ` · ${tr('recycling-ws.recycle.start_policy')}` : ''}`)), { value: one.name })));
      policy.value = policies.policies.some(({ name }) => name === keep) ? keep : policies.default;
      vla.refresh();
    }

    @eventChangeDelegateLight('.policy, .fallback')
    onChoice() { this.vla?.refresh(); }

    @eventClickDelegateLight('.go')
    onGo() { this.send('분리수거해'); }

    @eventClickDelegateLight('.back')
    onBack() { this.send('중지하고 처음위치로'); }

    @eventClickDelegateLight('.stop')
    onStop() { this.mission.stop(); }

    private send(command: string) { this.mission.start(command, this.chosen, this.fallback.value); }
  }

  return tagName;
};
