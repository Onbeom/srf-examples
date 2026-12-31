// <rl-recycling-recycle>: start · stop · stop and drive back, the mission policy, and what the mission says (mission_manager, engine/nodes/mission/mission_manager_node.hpp)
import { elementDefine, eventClickDelegateLight, onConnectedAfter, onConnectedBody, query } from '@dooboostore/simple-web-component';
import { say, t } from 'srf-viz/i18n';
import { elementOf, setLevel } from 'srf-viz/util';
import { field } from '../field.ts';
import type { Policies, RecycleStatus } from './RecycleHost.ts';
import type { RecycleMission } from './RecycleMission.ts';

export interface Recycle extends HTMLElement {
  mission: RecycleMission;
  tell(text: SrfViz.Said, level: string): void;
  /** chosen: taken instead of the default if it is in the list */
  showPolicies(policies: Policies, chosen?: string): void;
  /** the policy that was picked, '' = the default */
  readonly chosen: string;
  hear(status: RecycleStatus): void;
  /** the robot sent something: it is there */
  alive(): void;
  /** another robot is looked at */
  forget(): void;
  /** shown: the time since the last news goes on */
  run(): void;
  pause(): void;
}

const STATE: Record<string, [SrfViz.Said, string]> = {
  idle: [t('rl_recycling.common.idle'), ''], running: [t('rl_recycling.recycle.running'), 'warn'], done: [t('rl_recycling.common.done'), 'ok'],
  failed: [t('rl_recycling.common.failed'), 'bad'], stopped: [t('rl_recycling.common.stopped'), 'warn'],
};

export default (w: SrfViz.Host['window']) => {
  const tagName = 'rl-recycling-recycle';
  if (w.customElements.get(tagName)) return tagName;
  const element = elementOf(w.document);

  @elementDefine(tagName, { window: w })
  class RecycleImpl extends w.HTMLElement implements Recycle {
    mission!: RecycleMission;
    @query('.go') private go!: HTMLButtonElement;
    @query('.stop') private stop!: HTMLButtonElement;
    @query('.back') private back!: HTMLButtonElement;
    @query('.policy') private policy!: HTMLSelectElement | null;
    @query('.reply') private reply!: HTMLElement;
    @query('.state') private state!: HTMLElement | null;
    @query('.blocked') private blocked!: HTMLElement;
    @query('.details') private details!: HTMLElement;
    private policies: Policies | null = null;
    private last: RecycleStatus | null = null;
    private heard = 0;
    private timer = 0;

    @onConnectedBody
    render() {
      return `
        <style>
          rl-recycling-recycle { display: contents; }
          rl-recycling-recycle .btn-row > button { white-space: nowrap; flex: 1 0 auto; }
        </style>
        <div class="btn-row">
          <button type="button" class="go primary">${t('rl_recycling.recycle.recycling')}</button>
          <button type="button" class="stop danger">${t('rl_recycling.common.stop')}</button>
          <button type="button" class="back">${t('rl_recycling.recycle.stop_and_go_back_to')}</button>
        </div>
        ${field('', t('rl_recycling.recycle.mission_policy'), '<select class="policy"></select>')}
        ${field('reply', t('rl_recycling.recycle.reply'))}
        ${field('state', t('rl_recycling.recycle.status'))}
        ${field('blocked', t('rl_recycling.common.blocked'))}
        ${field('details', t('rl_recycling.recycle.details'))}
      `;
    }

    @onConnectedAfter
    start() {
      say(this.go, t('rl_recycling.recycle.nearest_first_drive_up_check'), 'title');
      say(this.stop, t('rl_recycling.recycle.stops_the_mission_the_robot'), 'title');
      say(this.back, t('rl_recycling.recycle.stops_the_mission_and_drives'), 'title');
      say(this.policy!, t('rl_recycling.recycle.the_mission_settings_file_for'), 'title');
      if (this.policies) this.showPolicies(this.policies);
      this.show();
    }

    run() {
      this.show();
      this.timer = w.setInterval(() => this.show(), 1000);
    }

    pause() { w.clearInterval(this.timer); }

    tell(text: SrfViz.Said, level: string) { setLevel(this.reply, text, level); }

    get chosen() { return this.policy && this.policy.value !== this.policies?.default ? this.policy.value : ''; }

    showPolicies(policies: Policies, chosen = '') {
      this.policies = policies;
      if (!this.policy) return;  // the panel was not opened yet: start() shows them
      this.policy.replaceChildren(...policies.policies.map(({ name }) => Object.assign(element('option', '', t((tr) => `${name}${name === policies.default ? ` · ${tr('rl_recycling.recycle.default')}` : ''}`)), { value: name })));
      this.policy.value = policies.policies.some(({ name }) => name === chosen) ? chosen : policies.default;
    }

    hear(status: RecycleStatus) {
      this.last = status;
      this.alive();
      this.show();
    }

    alive() { this.heard = performance.now(); }

    forget() {
      this.last = null;
      if (this.state) for (const node of [this.state, this.blocked, this.details]) setLevel(node, '-');
    }

    @eventClickDelegateLight('.go')
    onGo() { this.send('분리수거해'); }

    @eventClickDelegateLight('.back')
    onBack() { this.send('중지하고 처음위치로'); }

    @eventClickDelegateLight('.stop')
    onStop() { this.mission.stop(); }

    private send(command: string) { this.mission.start(command, this.policy!.value); }

    private show() {
      const { last, state } = this;
      if (!last || !state) return;  // nothing heard, or the panel was not opened yet: start() shows it
      const silent = performance.now() - this.heard;
      if (silent > 5000) {
        setLevel(state, t('rl_recycling.common.lost_no_news_for_s', Math.round(silent / 1000)), 'bad');
        setLevel(this.blocked, '-');
        setLevel(this.details, '-');
        return;
      }
      const [text, level] = STATE[last.state] ?? [last.state, ''];
      const phase = last.phase ? ` · [${last.phase}${last.target ? ` ${last.target}` : ''}]` : '';  // 탐색 · 대상 이동 · lockon · 줍기 · bin 이동 · place · 귀환
      setLevel(state, t((tr) => `${tr(text)}${last.command ? ` · ${last.command}` : ''}${phase}`), level);
      if (typeof last.waiting !== 'boolean') setLevel(this.blocked, '-');
      else setLevel(this.blocked, last.waiting ? t((tr) => `${tr('rl_recycling.recycle.waiting')}${last.waiting_reason ? ` · ${last.waiting_reason}` : ''}`) : t('rl_recycling.common.none'), last.waiting ? 'warn' : 'ok');
      setLevel(this.details, last.detail || '-');
    }
  }

  return tagName;
};
