// <multi-snake-formation-driving-robot>: one robot in the panel. Its number, battery and state, the gap to the one ahead, and the buttons that tell it where to go
import { elementDefine, eventChangeDelegateLight, eventClickDelegateLight, onConnectedAfter, onConnectedBody, query } from '@dooboostore/simple-web-component';
import { say, t } from 'srf-viz/i18n';
import { elementOf } from 'srf-viz/util';
import { stateOf } from '../state.ts';
import { batteryColor, colorOf, type Picking, type Robot, type Status } from '../types.ts';
import { told } from './told.ts';

export interface RobotRow extends HTMLElement {
  /** tells the control room, and shows why it was refused */
  ask(method: string, params: object): void;
  /** "Initial pose" or "Pick a goal", null = it was pressed again */
  pick(what: Picking): void;
  show(robot: Robot, status: Status): void;
  showPicking(what: Picking): void;
}

export default (w: Window) => {
  const tagName = 'multi-snake-formation-driving-robot';
  if (w.customElements.get(tagName)) return tagName;
  const element = elementOf(w.document);

  @elementDefine(tagName, { window: w })
  class RobotRowImpl extends w.HTMLElement implements RobotRow {
    ask!: RobotRow['ask'];
    pick!: RobotRow['pick'];
    private robot!: Robot;
    private status!: Status;
    private picking: Picking = null;
    @query('.badge') private badge!: HTMLElement | null;
    @query('.name') private name!: HTMLElement;
    @query('.battery') private battery!: HTMLElement;
    @query('.state') private state!: HTMLElement;
    @query('.number') private number!: HTMLSelectElement;
    @query('.detail') private detail!: HTMLElement;
    @query('.gap input') private gap!: HTMLInputElement;
    @query('.auto') private auto!: HTMLButtonElement;
    @query('.place') private place!: HTMLButtonElement;
    @query('.pose') private pose!: HTMLButtonElement;
    @query('.charge') private charge!: HTMLButtonElement;
    @query('.take') private take!: HTMLButtonElement;
    @query('.back') private back!: HTMLButtonElement;

    @onConnectedBody
    render() {
      const button = (name: string, key: string) => `<button type="button" class="${name}">${t(`multi-snake-formation-driving.panel.${key}`)}</button>`;
      return `
        <div class="head"><span class="badge"></span><div class="who"><b class="name"></b><span class="state"></span></div><span class="battery"></span><select class="number"></select></div>
        <div class="detail"></div>
        <label class="gap">${t('multi-snake-formation-driving.panel.gap')}<input type="number" min="20" max="200" step="5">cm</label>
        <div class="tools">
          ${button('auto', 'automatic')}
          ${button('place', 'place')}
          ${button('pose', 'initial_pose')}
          ${button('charge', 'charge')}
          ${button('take', 'take_number')}
          ${button('back', 'come_back')}
        </div>
      `;
    }

    @onConnectedAfter
    start() {
      say(this.number, t('multi-snake-formation-driving.panel.number'), 'title');
      say(this.battery, t('opencr-srf.common.battery'), 'title');
      say(this.auto, t('multi-snake-formation-driving.panel.automatic_hint'), 'title');
      say(this.place, t('multi-snake-formation-driving.panel.place_hint'), 'title');
      this.draw();  // it was told before there was a body
      this.showPicking(this.picking);
    }

    show(robot: Robot, status: Status) {
      this.robot = robot;
      this.status = status;
      this.draw();
    }

    showPicking(what: Picking) {
      this.picking = what;
      if (!this.badge) return;
      this.pose.classList.toggle('primary', this.isPicking('pose'));
      this.place.classList.toggle('primary', this.isPicking('place'));
    }

    private isPicking(what: 'pose' | 'place') { return this.picking?.robot.app === this.robot.app && this.picking.what === what; }
    private togglePick(what: 'pose' | 'place') { this.pick(this.isPicking(what) ? null : { robot: this.robot, what }); }
    private tell(method: string, params: object = {}) { this.ask(method, { app: this.robot.app, ...params }); }

    @eventClickDelegateLight('.auto')
    onAuto() {
      if (this.isPicking('place')) this.pick(null);
      this.tell('go_by_itself');
    }
    @eventClickDelegateLight('.place') onPlace() { this.togglePick('place'); }
    @eventClickDelegateLight('.pose') onPose() { this.togglePick('pose'); }
    @eventClickDelegateLight('.charge') onCharge() { this.tell('charge'); }
    @eventClickDelegateLight('.take') onTake() { this.tell('take_number'); }
    @eventClickDelegateLight('.back') onBack() { this.tell('come_back'); }

    @eventChangeDelegateLight('.number')
    onNumber() {
      this.tell('number', { number: Number(this.number.value) });
      this.number.blur();  // from now on it shows what the control room says
    }
    @eventChangeDelegateLight('.gap input')
    onGap() { if (this.gap.reportValidity() && this.gap.value) this.tell('gap', { gap: Number(this.gap.value) / 100 }); }

    private draw() {
      if (!this.badge) return;
      const { robot, status } = this, { running, robots } = status;
      const number = robot.number ?? 0, away = robot.state === 'charging' || robot.state === 'charged';
      this.badge.textContent = number ? String(number) : '–';
      this.badge.style.background = colorOf(number);
      this.name.textContent = robot.name;
      const battery = status.batteries[robot.app];
      this.battery.textContent = battery === undefined ? '' : `🔋 ${battery}%`;
      this.battery.style.color = battery === undefined ? '' : batteryColor(battery);
      say(this.state, t(...stateOf(robot, status)));
      say(this.detail, status.map_errors[robot.app] ?? told(robot.state === 'waiting' ? '' : robot.detail ?? ''));
      if (this.number.options.length !== robots.length + 1) this.number.replaceChildren(...['–', ...robots.map((_, i) => String(i + 1))].map((text, i) => Object.assign(element('option', '', text), { value: String(i) })));
      if (w.document.activeElement !== this.number) this.number.value = String(number);
      if (w.document.activeElement !== this.gap) this.gap.value = robot.gap === undefined ? '' : String(Math.round(robot.gap * 100));
      this.gap.disabled = robot.gap === undefined;
      this.number.disabled = away || (running && !number);
      for (const option of this.number.options) option.disabled = running && option.value !== '0' && Number(option.value) !== number;  // a robot can leave the line while it drives
      this.pose.disabled = running && robot.state !== 'waiting' && robot.state !== 'charged';
      for (const [button, on] of [[this.auto, robot.automatic], [this.place, !robot.automatic]] as const) { button.classList.toggle('on', on); button.setAttribute('aria-pressed', String(on)); }
      this.place.disabled = !robot.pose || !robot.home;
      this.charge.disabled = away || !robot.pose;
      this.take.disabled = !robot.pose || number > 0 || robot.state === 'charging' || robot.state === 'homing';
      this.back.disabled = !running || !number || robot.state !== 'waiting';
    }
  }

  return tagName;
};
