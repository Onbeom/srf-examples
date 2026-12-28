// <openarm-arms>: the joints of each arm, where they are between their limits, and whether ROS 2 still sends them. It only shows
import { elementDefine, onConnectedAfter, onConnectedBody, onDisconnected } from '@dooboostore/simple-web-component';
import { say, t } from 'srf-viz/i18n';
import { element } from 'srf-viz/util';

/** what robot_description says of a joint: rad, a finger m */
interface Limits { linear: boolean; lower: number; upper: number }
interface Row { index: number; limits?: Limits; meter: HTMLMeterElement; value: HTMLElement }

export interface Arms extends HTMLElement {
  /** joint_states as it came, and the URDF */
  show(names: readonly string[], positions: readonly number[], urdf: string): void;
  clear(): void;
}

const SILENT_MS = 1000, DRAW_MS = 100;

/** the joints that move by themselves: the second finger follows the first (mimic) */
function limitsOf(urdf: string) {
  const joints = new Map<string, Limits>();
  for (const joint of new DOMParser().parseFromString(urdf, 'text/xml').querySelectorAll('robot > joint')) {
    const limit = joint.querySelector('limit');
    if (!limit || joint.querySelector('mimic')) continue;
    joints.set(joint.getAttribute('name')!, { linear: joint.getAttribute('type') === 'prismatic', lower: Number(limit.getAttribute('lower')), upper: Number(limit.getAttribute('upper')) });
  }
  return joints;
}

const inUnit = (value: number, linear?: boolean) => (linear ? `${(value * 1000).toFixed(1)} mm` : `${(value * (180 / Math.PI)).toFixed(1)}°`);

export default (w: Window) => {
  const tagName = 'openarm-arms';
  if (w.customElements.get(tagName)) return tagName;

  @elementDefine(tagName, { window: w })
  class ArmsImpl extends w.HTMLElement implements Arms {
    private rows: Row[] = [];
    private drawn = '';  // the names and the URDF that the rows were made of
    private names: readonly string[] = [];
    private positions: readonly number[] = [];
    private urdf = '';
    private at = 0;  // when the last joint_states came, 0 = never
    private timer = 0;

    @onConnectedBody
    render() {
      return `
        <style>
          openarm-arms { display: block; }
          openarm-arms h4 { margin: 12px 0 4px; }
          openarm-arms .joint { display: grid; grid-template-columns: 7.5em 1fr 5.5em; gap: 8px; align-items: center; padding: 3px 0; }
          openarm-arms .joint > .value { text-align: right; font-variant-numeric: tabular-nums; }
          openarm-arms meter { width: 100%; }
          openarm-arms .old { opacity: .45; }
        </style>
        <div class="state"></div>
        <div class="arms"></div>
      `;
    }

    @onConnectedAfter
    start() {
      this.timer = w.setInterval(() => this.draw(), DRAW_MS);
      this.draw();
    }

    @onDisconnected
    stop() { w.clearInterval(this.timer); }

    show(names: readonly string[], positions: readonly number[], urdf: string) {
      [this.names, this.positions, this.urdf, this.at] = [names, positions, urdf, Date.now()];
    }

    clear() {
      [this.names, this.positions, this.urdf, this.at] = [[], [], '', 0];
    }

    private draw() {
      const state = this.querySelector<HTMLElement>('.state')!, arms = this.querySelector<HTMLElement>('.arms')!;
      const silent = Date.now() - this.at, old = silent > SILENT_MS;
      say(state, !this.at ? t('openarm.waiting') : old ? t('openarm.silent', Math.floor(silent / 1000)) : t('openarm.connected'));
      state.style.color = old ? '#ff6b6b' : '#54d18c';
      arms.classList.toggle('old', old);
      const made = JSON.stringify([this.names, this.urdf]);
      if (made !== this.drawn) {
        this.drawn = made;
        this.make(arms);
      }
      for (const { index, limits, meter, value } of this.rows) {
        const at = this.positions[index];
        meter.value = at;
        value.textContent = inUnit(at, limits?.linear);
      }
    }

    private make(arms: HTMLElement) {
      const joints = limitsOf(this.urdf), sides = new Map<string, HTMLElement>();
      this.rows = [];
      arms.replaceChildren();
      const sorted = this.names.map((name, index) => ({ name, index, limits: joints.get(name) }))
        .sort((a, b) => Number(!!a.limits?.linear) - Number(!!b.limits?.linear) || a.name.localeCompare(b.name));  // the gripper stands last
      for (const { name, index, limits } of sorted) {
        const [, side, rest] = /(left|right)_(.+)$/.exec(name) ?? ['', 'other', name];
        if (joints.size && !limits) continue;
        if (!sides.has(side)) {
          const one = element('section');
          one.append(element('h4', '', t(`openarm.${side}`)));
          sides.set(side, one);
        }
        const row = element('div', 'joint'), label = element('span', '', limits?.linear ? t('openarm.gripper') : rest), value = element('span', 'value');
        const meter = document.createElement('meter');
        label.title = name;
        meter.setAttribute('aria-label', name);
        if (limits) {
          [meter.min, meter.max] = [limits.lower, limits.upper];
          meter.title = `${inUnit(limits.lower, limits.linear)} … ${inUnit(limits.upper, limits.linear)}`;
        } else {
          meter.hidden = true;
        }
        row.append(label, meter, value);
        sides.get(side)!.append(row);
        this.rows.push({ index, limits, meter, value });
      }
      arms.append(...sides.values());
    }
  }

  return tagName;
};
