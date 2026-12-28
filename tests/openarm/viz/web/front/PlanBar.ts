// <openarm-plan>: the bar under the OpenArm tab. What was planned, a slider through its time, and the button that sends the arm there
import { elementDefine, eventClickDelegateLight, onConnectedAfter, onConnectedBody } from '@dooboostore/simple-web-component';
import { say, t } from 'srf-viz/i18n';
import { select } from 'srf-viz/util';

/** ways to plan: the planner_id of srf-manipulation */
export const PLANNERS = { straight: 'srf_moveit/CartesianPlanner', joint: 'srf_moveit/JointSpacePlanner' } as const;
export type Way = keyof typeof PLANNERS;

export interface PlanShown { side: string; phase: 'planning' | 'ready' | 'going' | 'failed'; text: SrfViz.Said; time: number; seconds: number; playing: boolean }
export interface PlanBar extends HTMLElement {
  onWay: (way: Way) => void;
  onPlay: () => void;
  onSeek: (time: number) => void;
  onExecute: () => void;
  /** also "stop" while the arm goes */
  onCancel: () => void;
  way: Way;
  /** null = nothing planned */
  show(plan: PlanShown | null): void;
}

export default (w: Window) => {
  const tagName = 'openarm-plan';
  if (w.customElements.get(tagName)) return tagName;

  @elementDefine(tagName, { window: w })
  class PlanBarImpl extends w.HTMLElement implements PlanBar {
    onWay = (_way: Way) => {};
    onPlay = () => {};
    onSeek = (_time: number) => {};
    onExecute = () => {};
    onCancel = () => {};
    private chosen: Way = 'straight';
    private drawn: unknown[] = [];

    @onConnectedBody
    render() {
      return `
        <style>
          openarm-plan { position: absolute; left: 12px; right: 12px; bottom: 34px; padding: 10px 12px; background: #0f1722f2; border: 1px solid #2b3a50; border-radius: 8px; }
          openarm-plan:not([data-phase]) { display: none; }
          openarm-plan > div { display: flex; flex-wrap: wrap; gap: 8px 10px; align-items: center; }
          openarm-plan > div + div { margin-top: 8px; }
          openarm-plan .text { flex: 1; min-width: 9em; color: #54d18c; overflow-wrap: anywhere; }
          openarm-plan[data-phase=failed] .text { color: #ff6b6b; }
          openarm-plan label { display: flex; gap: 6px; align-items: center; }
          openarm-plan .time { font-variant-numeric: tabular-nums; }
          openarm-plan input { flex: 1; min-width: 8em; margin: 0; }
          openarm-plan .execute { background: #1f6f4a; border-color: #54d18c; font-weight: 600; }
          openarm-plan:not([data-phase=ready]) :is(.play, .execute), openarm-plan:is([data-phase=planning], [data-phase=failed]) :is(input, .time), openarm-plan[data-phase=going] label { display: none; }
        </style>
        <div>
          <b class="side"></b><span class="text" role="status"></span>
          <label>${t('openarm.way')}</label>
        </div>
        <div>
          <button type="button" class="play"></button>
          <input type="range" min="0" step="0.01">
          <span class="time"></span>
          <button type="button" class="execute">${t('openarm.execute')}</button>
          <button type="button" class="cancel"></button>
        </div>
      `;
    }

    get way() { return this.chosen; }
    set way(way: Way) {
      this.chosen = way;
      const box = this.querySelector('select');  // drawn a moment after the element is made
      if (box) box.value = way;
    }

    private box<K extends keyof HTMLElementTagNameMap>(tag: K) { return this.querySelector(tag)!; }
    private at(selector: string) { return this.querySelector<HTMLElement>(selector)!; }

    @onConnectedAfter
    listen() {
      select(this.box('label'), [{ value: 'straight', label: t('openarm.way_straight') }, { value: 'joint', label: t('openarm.way_joint') }]).value = this.chosen;
      this.box('select').addEventListener('change', () => { this.chosen = this.box('select').value as Way; this.onWay(this.chosen); });
      this.box('input').addEventListener('input', () => this.onSeek(Number(this.box('input').value)));
    }

    @eventClickDelegateLight('.play') play() { this.onPlay(); }
    @eventClickDelegateLight('.execute') execute() { this.onExecute(); }
    @eventClickDelegateLight('.cancel') cancel() { this.onCancel(); }

    show(plan: PlanShown | null) {
      if (!plan) {
        this.drawn = [];
        delete this.dataset.phase;
        return;
      }
      const { side, phase, text, time, seconds, playing } = plan, made = [side, phase, text, playing, seconds];
      if (made.some((value, i) => value !== this.drawn[i])) {
        this.drawn = made;
        this.dataset.phase = phase;
        say(this.at('.side'), t(`openarm.${side}`));
        say(this.at('.text'), text);
        say(this.at('.play'), playing ? t('openarm.pause') : t('openarm.preview'));
        say(this.at('.cancel'), phase === 'going' ? t('openarm.stop') : t('openarm.cancel'));
        this.at('.cancel').classList.toggle('danger', phase === 'going');
        this.box('input').max = String(seconds);
        this.box('input').disabled = phase === 'going';
      }
      this.box('input').value = String(time);
      const clock = `${time.toFixed(1)} / ${seconds.toFixed(1)} s`;
      if (this.at('.time').textContent !== clock) this.at('.time').textContent = clock;
    }
  }

  return tagName;
};
