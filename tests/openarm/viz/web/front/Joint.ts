// <openarm-joint>: one joint. Its angle, its load, what is wrong with it, and its torque; while this page moves the arms also a slider and a box for the angle
import { elementDefine, onConnectedAfter, onConnectedBody } from '@dooboostore/simple-web-component';
import { say, t } from 'srf-viz/i18n';
import { setLevel } from 'srf-viz/util';

/** what robot_description says of a joint: rad and N·m, a finger m and N. effort: the most its motor may give, 0 = not told */
export interface Limits { linear: boolean; lower: number; upper: number; effort: number }

export interface Joint extends HTMLElement {
  /** set before the element is on the page. label: how it is called here */
  joint: string;
  label: SrfViz.Said;
  limits?: Limits;
  /** a person wants it there: rad (m), within the limits */
  onMove(to: number): void;
  /** a person switches its torque */
  onTorque(on: boolean): void;
  /** goal: where it is on its way to, undefined = it stands */
  show(position: number, effort: number | undefined, goal: number | undefined): void;
  /** torque: null = nobody says so. error: '' = nothing is wrong */
  state(torque: boolean | null, error: string): void;
}

const DEGREES = 180 / Math.PI, CONFIRM_MS = 3000;
export const nearOf = (linear?: boolean) => (linear ? 0.0005 : 0.005);

export default (w: Window) => {
  const tagName = 'openarm-joint';
  if (w.customElements.get(tagName)) return tagName;

  @elementDefine(tagName, { window: w })
  class JointImpl extends w.HTMLElement implements Joint {
    joint = '';
    label: SrfViz.Said = '';
    limits?: Limits;
    onMove!: Joint['onMove'];
    onTorque!: Joint['onTorque'];
    private torque: boolean | null = null;
    private sure = 0;  // until then the next press lets it go

    private get scale() { return this.limits?.linear ? 1000 : DEGREES; }
    private get unit() { return this.limits?.linear ? 'mm' : '°'; }

    @onConnectedBody
    render() {
      const limits = this.limits, scale = this.scale, unit = this.unit;
      const range = limits ? `min="${limits.lower}" max="${limits.upper}"` : '', step = limits?.linear ? 0.0005 : 0.005;
      return `
        <style>
          openarm-joint { display: grid; grid-template-columns: 4em 1fr auto auto; gap: 1px 8px; align-items: center; padding: 4px 0; }
          openarm-joint :is(.load, .angle) { text-align: right; font-variant-numeric: tabular-nums; }
          openarm-joint .load { color: #8fa3bd; }
          openarm-joint .angle { min-width: 4.4em; }
          openarm-joint label { display: flex; align-items: center; gap: 2px; }
          openarm-joint input[type=number] { width: 4.6em; padding: 1px 3px; text-align: right; font-variant-numeric: tabular-nums; }
          openarm-joint :is(meter, input[type=range]) { grid-column: 1 / -1; width: 100%; margin: 0; }
          openarm-joint .torque { padding: 0 7px; font-size: 11px; min-width: 3.4em; }
          openarm-joint .torque[aria-checked=true] { background: #1f6f4a; border-color: #54d18c; }
          openarm-joint .torque.sure { background: #7a4a12; border-color: #ffb36b; }
          openarm-joint .error { grid-column: 1 / -1; color: #ff6b6b; overflow-wrap: anywhere; }
          openarm-joint .error:empty { display: none; }
          openarm-arms.driving openarm-joint :is(meter, .angle), openarm-arms:not(.driving) openarm-joint :is(input, label) { display: none; }
        </style>
        <span title="${this.joint}">${this.label}</span>
        <span class="load" title="${limits?.effort ? `≤ ${limits.effort} ${limits.linear ? 'N' : 'N·m'}` : ''}"></span>
        <span class="angle"></span>
        <label><input type="number" aria-label="${this.joint}" ${limits ? `min="${(limits.lower * scale).toFixed(1)}" max="${(limits.upper * scale).toFixed(1)}"` : 'disabled'} step="${limits?.linear ? 0.5 : 1}">${unit}</label>
        <button type="button" class="torque" role="switch" aria-label="${t('openarm.torque_of', this.joint)}"></button>
        <meter ${range} ${limits ? '' : 'hidden'} aria-label="${this.joint}"></meter>
        <input type="range" ${range} step="${step}" ${limits ? '' : 'disabled'} aria-label="${this.joint}">
        <span class="error" role="alert"></span>
      `;
    }

    @onConnectedAfter
    listen() {
      this.slider.addEventListener('input', () => this.onMove(Number(this.slider.value)));
      this.box.addEventListener('change', () => {
        const wanted = Number(this.box.value) / this.scale, limits = this.limits;
        if (this.box.value !== '' && limits && Number.isFinite(wanted)) this.onMove(Math.min(limits.upper, Math.max(limits.lower, wanted)));
        this.box.blur();
      });
      this.switch.addEventListener('click', () => this.press());
      this.state(null, '');
    }

    private get slider() { return this.querySelector<HTMLInputElement>('input[type=range]')!; }
    private get box() { return this.querySelector<HTMLInputElement>('input[type=number]')!; }
    private get switch() { return this.querySelector<HTMLButtonElement>('.torque')!; }

    /** letting go asks once more: the joint falls */
    private press() {
      if (this.torque === null) return;
      if (this.torque && performance.now() > this.sure) {
        this.sure = performance.now() + CONFIRM_MS;
        w.setTimeout(() => this.drawTorque(), CONFIRM_MS + 50);
      } else {
        this.sure = 0;
        this.onTorque(!this.torque);
      }
      this.drawTorque();
    }

    private drawTorque() {
      const sure = performance.now() < this.sure, button = this.switch;
      button.disabled = this.torque === null;
      button.classList.toggle('sure', sure);
      button.setAttribute('aria-checked', String(this.torque === true));
      say(button, sure ? t('openarm.torque_sure') : this.torque === null ? '-' : t(this.torque ? 'openarm.torque_on' : 'openarm.torque_off'));
    }

    show(position: number, effort: number | undefined, goal: number | undefined) {
      const { limits, scale, unit } = this, load = this.querySelector<HTMLElement>('.load')!;
      this.querySelector('meter')!.value = position;
      this.querySelector('.angle')!.textContent = `${(position * scale).toFixed(1)}${limits?.linear ? ' ' : ''}${unit}`;
      if (w.document.activeElement !== this.box) this.box.value = ((goal ?? position) * scale).toFixed(1);
      if (goal === undefined) this.slider.value = String(position);
      const part = effort !== undefined && limits?.effort ? Math.abs(effort) / limits.effort : 0;
      setLevel(load, effort === undefined || !Number.isFinite(effort) ? '' : `${effort.toFixed(effort > -10 && effort < 10 ? 2 : 1)} ${limits?.linear ? 'N' : 'N·m'}`, part > 0.9 ? 'bad' : part > 0.6 ? 'warn' : '');
    }

    state(torque: boolean | null, error: string) {
      if (torque !== this.torque) this.sure = 0;
      this.torque = torque;
      this.drawTorque();
      this.querySelector('.error')!.textContent = error && `E ${error}`;
    }
  }

  return tagName;
};
