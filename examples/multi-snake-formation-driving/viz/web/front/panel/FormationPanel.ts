// <multi-snake-formation-driving-panel>: the tab on the right. Start, stop and back to the initial poses for all; a row for every robot with its number, initial pose, charging, taking the last number and coming back
import { elementDefine, eventClickDelegateLight, onConnectedAfter, onConnectedBody, query } from '@dooboostore/simple-web-component';
import { say, t } from 'srf-viz/i18n';
import { elementOf } from 'srf-viz/util';
import type { Charger, Picking, Reply, Status } from '../types.ts';
import defineRobotRow, { type RobotRow } from './RobotRow.ts';
import { told } from './told.ts';

export interface FormationPanel extends HTMLElement {
  /** formation/<method> of the gateway */
  call(method: string, params?: object): Promise<Reply>;
  /** calls, and shows why it was refused */
  ask(method: string, params?: object): Promise<void>;
  /** "Initial pose" or "Pick a goal" of a robot, null = it was pressed again */
  pick(what: Picking): void;
  show(status: Status): void;
  /** it was picked or given up */
  showPicking(what: Picking): void;
}

export default (w: Window) => {
  const tagName = 'multi-snake-formation-driving-panel';
  if (w.customElements.get(tagName)) return tagName;
  const element = elementOf(w.document), robotRow = defineRobotRow(w);

  @elementDefine(tagName, { window: w })
  class FormationPanelImpl extends w.HTMLElement implements FormationPanel {
    call!: FormationPanel['call'];
    pick!: FormationPanel['pick'];
    private rows = new Map<string, RobotRow>();  // App →
    private picking: Picking = null;
    private status: Status | null = null;
    @query('.start') private startButton!: HTMLButtonElement | null;
    @query('.why') private why!: HTMLElement;
    @query('.message') private message!: HTMLElement;
    @query('.robots') private robots!: HTMLElement;
    @query('.chargers') private chargers!: HTMLElement;

    @onConnectedBody
    render() {
      return `
        <style>
          multi-snake-formation-driving-panel { display: block; font-size: 13px; }
          multi-snake-formation-driving-panel button { min-height: 34px; }
          multi-snake-formation-driving-panel button:disabled { opacity: .4; cursor: default; }
          multi-snake-formation-driving-panel .mission { display: grid; grid-template-columns: 1fr 1fr 1fr; gap: 6px; }
          multi-snake-formation-driving-panel .tools .on { border-color: var(--accent); color: var(--accent); }
          multi-snake-formation-driving-panel .stop { border-color: var(--bad); color: var(--bad); }
          multi-snake-formation-driving-panel .why { margin: 8px 0 0; color: var(--warn); }
          multi-snake-formation-driving-panel .why.ok { color: var(--accent); }
          multi-snake-formation-driving-panel .message { margin: 4px 0 0; color: var(--bad); overflow-wrap: anywhere; }
          multi-snake-formation-driving-panel .title { margin: 14px 0 6px; color: var(--muted); font-size: 12px; }
          multi-snake-formation-driving-robot { display: block; border: 1px solid var(--line); border-radius: 8px; padding: 8px; margin-bottom: 6px; }
          multi-snake-formation-driving-panel .head { display: flex; align-items: center; gap: 8px; }
          multi-snake-formation-driving-panel .badge { width: 28px; height: 28px; border-radius: 50%; display: grid; place-items: center; color: #0c0f14; font-weight: 800; flex: none; }
          multi-snake-formation-driving-panel .who { flex: 1; min-width: 0; }
          multi-snake-formation-driving-panel .who b { display: block; overflow: hidden; text-overflow: ellipsis; white-space: nowrap; }
          multi-snake-formation-driving-panel .battery { flex: none; font-weight: 600; font-variant-numeric: tabular-nums; }
          multi-snake-formation-driving-panel .state, multi-snake-formation-driving-panel .detail { color: var(--muted); font-size: 12px; }
          multi-snake-formation-driving-panel .detail { color: var(--warn); overflow-wrap: anywhere; }
          multi-snake-formation-driving-panel .detail:empty, multi-snake-formation-driving-panel .message:empty { display: none; }
          multi-snake-formation-driving-panel select { font: inherit; min-height: 34px; padding: 2px 6px; }
          multi-snake-formation-driving-panel .gap { display: flex; align-items: center; gap: 6px; margin-top: 8px; color: var(--muted); }
          multi-snake-formation-driving-panel .gap input { width: 72px; min-height: 34px; margin-left: auto; font: inherit; text-align: right; }
          multi-snake-formation-driving-panel .tools { display: grid; grid-template-columns: 1fr 1fr; gap: 6px; margin-top: 8px; }
          multi-snake-formation-driving-panel .charger { display: flex; justify-content: space-between; padding: 5px 2px; border-bottom: 1px solid var(--line); }
        </style>
        <div class="mission">
          <button type="button" class="start primary">${t('multi-snake-formation-driving.panel.start')}</button>
          <button type="button" class="stop">${t('multi-snake-formation-driving.panel.stop')}</button>
          <button type="button" class="home">${t('multi-snake-formation-driving.panel.home')}</button>
        </div>
        <div class="why"></div>
        <div class="message"></div>
        <div class="title">${t('multi-snake-formation-driving.panel.robots')}</div>
        <div class="robots"></div>
        <div class="title">${t('multi-snake-formation-driving.panel.chargers')}</div>
        <div class="chargers"></div>
      `;
    }

    @eventClickDelegateLight('.start') onStart() { this.ask('start'); }
    // a pick that is still open must not send a robot off after this
    @eventClickDelegateLight('.stop') onStop() { this.ask('stop'); this.pick(null); }
    @eventClickDelegateLight('.home') onHome() { this.ask('home'); this.pick(null); }

    async ask(method: string, params: object = {}) {
      const reply = await this.call(method, params).catch((error: Error) => ({ ok: false, error: error.message }));
      say(this.message, reply.ok ? '' : told(reply.error));
    }

    show(status: Status) {
      this.status = status;
      this.draw();
    }

    /** also when it was told before there was a body */
    @onConnectedAfter
    draw() {
      const { status, startButton, rows } = this;
      if (!status || !startButton) return;
      startButton.disabled = status.running || status.blocked !== '';
      this.why.classList.toggle('ok', status.running || !status.blocked);
      say(this.why, status.running ? (status.note ? told(status.note) : t('multi-snake-formation-driving.panel.running')) : status.blocked ? told(status.blocked) : t('multi-snake-formation-driving.panel.ready'));
      for (const [app, row] of rows) if (!status.robots.some((robot) => robot.app === app)) { row.remove(); rows.delete(app); }
      for (const robot of status.robots) {
        const row = rows.get(robot.app) ?? this.newRow();
        row.show(robot, status);
        if (rows.get(robot.app) === row) continue;
        rows.set(robot.app, row);
        this.robots.append(row);
      }
      this.showChargers(status.chargers);
    }

    showPicking(what: Picking) {
      this.picking = what;
      for (const row of this.rows.values()) row.showPicking(what);
    }

    private newRow(): RobotRow {
      const row = w.document.createElement(robotRow) as RobotRow;
      row.ask = (method, params) => { this.ask(method, params); };
      row.pick = (what) => this.pick(what);
      row.showPicking(this.picking);
      return row;
    }

    private showChargers(chargers: Charger[]) {
      this.chargers.replaceChildren(...chargers.map(({ name, robot }) => {
        const row = element('div', 'charger');
        row.append(element('span', '', `⚡ ${name}`), element('span', robot ? '' : 'muted', robot || t('multi-snake-formation-driving.panel.free')));
        return row;
      }));
    }
  }

  return tagName;
};
