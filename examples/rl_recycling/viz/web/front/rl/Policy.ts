// <rl-recycling-policy>: the learned policies, driving (engine/controllers/rl_nav_controller) and picking (engine/nodes/rl_pick/rl_pick_node), as their diagnostics tell them every second
//   버튼 글은 누른 것이 아니라 로봇이 알려 준 enable 을 따른다
import { elementDefine, eventClickDelegateLight, onConnectedAfter, onConnectedBody, query } from '@dooboostore/simple-web-component';
import { say, t } from 'srf-viz/i18n';
import { setLevel } from 'srf-viz/util';
import { field } from '../field.ts';
import type { PolicySwitch } from './PolicySwitch.ts';

export type Diagnostics = SrfViz.Messages[10];
type Status = Diagnostics['status'][number];

export interface Policy extends HTMLElement {
  /** the folder of the driving policy: 진단에는 실렸는지만 온다. null = not told */
  askFolder(): Promise<string | null>;
  switches: Record<'nav' | 'pick', PolicySwitch>;
  hear(diagnostics: Diagnostics): void;
  /** another robot is looked at */
  forget(): void;
  /** shown: asks for the folder and says when there is no news */
  run(): void;
  pause(): void;
}

/** the nodes of the learned policies */
export const NAV = 'rl_controller_server', PICK = 'rl_pick';
const STALE_MS = 5000;
const values = (status: Status) => new Map(status.values.map(({ key, value }) => [key, value]));
// 정책 폴더 → 보일 이름: 학습은 <시각>/policy 에 내보내므로 뒤의 두 칸
const modelName = (folder: string) => folder.split('/').filter(Boolean).slice(-2).join('/');

// 앞뒤 진단 두 장으로 지금 누가 모는지: steps = 정책이 돈 번, handovers = 켜져 있는데 RPP 로 넘긴 틱
function driver(status: Status, before: Status | null): [SrfViz.Said, string] {
  const now = values(status), old = before ? values(before) : now;
  const grew = (key: string) => Number(now.get(key)) > Number(old.get(key));
  if (now.get('enable') !== 'true') return [t('rl_recycling.rl.off_the_default_controller_rpp'), ''];
  if (grew('handovers')) return [t((tr) => `${tr('rl_recycling.rl.the_default_controller_rpp_drives')} · ${status.level > 0 ? status.message.replace(/^RPP: /, '') : now.get('last_handover') || tr('rl_recycling.rl.no_reason_given')}`), 'warn'];
  if (grew('steps')) return [t('rl_recycling.rl.the_policy_drives'), 'ok'];
  // 미션이 직접 바퀴를 굴릴 때 (둘러보기 · 다가서기) 도 여기다: 로봇이 섰다고 말하지 않는다
  return status.level > 0 ? [t('rl_recycling.rl.not_following_a_path_on', status.message), 'warn'] : [t('rl_recycling.rl.not_following_a_path_on_2'), 'ok'];
}

export default (w: SrfViz.Host['window']) => {
  const tagName = 'rl-recycling-policy';
  if (w.customElements.get(tagName)) return tagName;

  @elementDefine(tagName, { window: w })
  class PolicyImpl extends w.HTMLElement implements Policy {
    askFolder!: Policy['askFolder'];
    @query('.nav-state') private navState!: HTMLElement | null;
    @query('.nav-model') private navModel!: HTMLElement;
    @query('.nav-handover') private navHandover!: HTMLElement;
    @query('.pick-state') private pickState!: HTMLElement | null;
    @query('.pick-count') private pickCount!: HTMLElement;
    @query('.nav') private navButton!: HTMLButtonElement;
    @query('.pick') private pickButton!: HTMLButtonElement;
    switches!: Policy['switches'];
    private folder: string | null = null;
    private readonly last: Record<'nav' | 'pick', { status: Status; at: number } | null> = { nav: null, pick: null };
    private driving: ReturnType<typeof driver> = ['-', ''];
    private timers: number[] = [];

    @onConnectedBody
    render() {
      return `
        <style>rl-recycling-policy { display: contents; }</style>
        ${field('nav-state', t('rl_recycling.rl.driving'))}
        ${field('nav-model', t('rl_recycling.rl.driving_model'))}
        ${field('nav-handover', t('rl_recycling.rl.handovers'))}
        ${field('pick-state', t('rl_recycling.rl.picking'))}
        ${field('pick-count', t('rl_recycling.rl.picks'))}
        <div class="btn-row"><button type="button" class="nav"></button><button type="button" class="pick"></button></div>
      `;
    }

    @onConnectedAfter
    start() {
      say(this.navHandover, t('rl_recycling.rl.how_often_the_policy_was'), 'title');
      this.showNav();
      this.showPick();
    }

    hear({ status: all }: Diagnostics) {
      for (const status of all) {
        if (status.name.startsWith(`${NAV}: `)) {
          const before = this.fresh('nav')?.status ?? null;
          this.last.nav = { status, at: performance.now() };
          this.driving = driver(status, before);
          if (this.folder === null || !before) this.readFolder();
          this.showNav();
        } else if (status.name.startsWith(`${PICK}: `)) {
          this.last.pick = { status, at: performance.now() };
          this.showPick();
        }
      }
    }

    forget() {
      this.last.nav = this.last.pick = this.folder = null;
      this.showNav();
      this.showPick();
    }

    run() {
      this.showSilence();
      this.timers = [
        w.setInterval(() => this.showSilence(), 1000),
        w.setInterval(() => { if (this.fresh('nav')) this.readFolder(); }, 5000),  // 실행 중에 폴더를 바꿀 수 있다
      ];
    }

    pause() { for (const timer of this.timers) w.clearInterval(timer); }

    private showSilence() {
      if (!this.fresh('nav')) this.showNav();
      if (!this.fresh('pick')) this.showPick();
    }

    private fresh(what: 'nav' | 'pick') {
      const last = this.last[what];
      return last && performance.now() - last.at < STALE_MS ? last : null;
    }

    private async readFolder() { this.folder = await this.askFolder(); }

    @eventClickDelegateLight('.nav')
    onNav() { this.switches.nav.turn(); }

    @eventClickDelegateLight('.pick')
    onPick() { this.switches.pick.turn(); }

    private showSwitch(what: 'nav' | 'pick', on: boolean | null) {
      const button = what === 'nav' ? this.navButton : this.pickButton, policy = this.switches[what], { label } = policy;
      policy.on = on;
      say(button, on === null ? label : t((tr) => `${tr(label)}: ${on ? tr('rl_recycling.rl.turn_off') : tr('rl_recycling.rl.turn_on')}`));
      button.className = `${what} ${on ? 'danger' : 'primary'}`;
      button.disabled = on === null;
    }

    private showNav() {
      const last = this.fresh('nav'), { folder, navState } = this;
      if (!navState) return;  // the panel was not opened yet: start() shows it
      if (!last) {
        setLevel(navState, t((tr) => `${tr('rl_recycling.rl.no_news')} (${NAV})`));
        setLevel(this.navModel, '-');
        setLevel(this.navHandover, '-');
        this.showSwitch('nav', null);
        return;
      }
      const now = values(last.status), loaded = now.get('policy') === 'loaded', enabled = now.get('enable') === 'true';
      setLevel(navState, ...this.driving);
      setLevel(this.navModel, folder ? t((tr) => `${modelName(folder)} · ${loaded ? tr('rl_recycling.rl.loaded') : tr('rl_recycling.rl.not_loaded')}`) : folder === '' ? t('rl_recycling.rl.no_policy_folder_chosen') : '-', loaded ? 'ok' : enabled ? 'warn' : '');
      this.navModel.title = folder || '';
      const events = now.get('handover_events'), ticks = now.get('handovers'), reason = now.get('last_handover');
      setLevel(this.navHandover, t((tr) => `${events === undefined ? '' : `${tr('rl_recycling.rl.times', events)} · `}${tr('rl_recycling.rl.ticks', ticks)}${reason ? ` · ${tr('rl_recycling.rl.last', reason)}` : ''}`), Number(ticks) > 0 ? 'warn' : '');
      this.showSwitch('nav', enabled);
    }

    private showPick() {
      const last = this.fresh('pick'), { pickState } = this;
      if (!pickState) return;
      if (!last) {
        setLevel(pickState, t((tr) => `${tr('rl_recycling.rl.no_news')} (${PICK})`));
        setLevel(this.pickCount, '-');
        this.showSwitch('pick', null);
        return;
      }
      const now = values(last.status), on = now.get('enable') === 'true';
      setLevel(pickState, last.status.message || '-', last.status.level > 0 ? 'warn' : on ? 'ok' : '');
      setLevel(this.pickCount, t('rl_recycling.rl.times_failed', now.get('attempts'), now.get('failed')), Number(now.get('failed')) > 0 ? 'warn' : '');
      this.showSwitch('pick', on);
    }
  }

  return tagName;
};
