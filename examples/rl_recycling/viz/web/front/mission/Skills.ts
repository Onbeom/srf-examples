// <rl-recycling-skills>: the skills of the mission_manager (skills/status) — what each one does now, who holds the arm and the wheels, and a button to run each
//   실행 버튼은 엔진이 알려 준 스킬마다 (새 스킬은 viz 수정 없이 생긴다) — 사용중이면 눌린 모양, 자원이 겹치면 흐리게 + 툴팁 이유. 자세 · 팔 행동 스킬은 하나하나마다
//   시작 · 중지는 SkillRunner.ts
import { elementDefine, eventClickDelegateLight, onConnectedAfter, onConnectedBody, query } from '@dooboostore/simple-web-component';
import { say, t } from 'srf-viz/i18n';
import { button, elementOf, setLevel } from 'srf-viz/util';
import type { MarkerBook } from './MarkerBook.ts';
import type { Goal } from './MissionHost.ts';
import type { SkillStatus } from './Skill.ts';
import type { SkillRunner } from './SkillRunner.ts';

export interface Skills extends HTMLElement {
  runner: SkillRunner;
  /** 이동 스킬이 갈 수 있는 지도 마커 */
  book: MarkerBook;
  tell(text: SrfViz.Said, level?: string): void;
  show(status: SkillStatus): void;
  /** another robot is looked at: the place that was typed is not for it */
  forget(): void;
}

const BUSY = '사용중';  // 스킬이 보내는 상태의 말
const STATE: Record<string, [text: SrfViz.Said, lamp: string]> = {
  대기: [t('rl_recycling.common.idle'), '#5b6473'], [BUSY]: [t('rl_recycling.mission.in_use'), '#4ade80'], 완료: [t('rl_recycling.common.done'), '#5cc8ff'],
  실패: [t('rl_recycling.common.failed'), '#ff6b6b'], 중지: [t('rl_recycling.common.stopped'), '#ffb84d'],
};
// 실행 버튼 묶음. 표에 없는 새 스킬은 마지막 "기타"
const GROUPS: [name: SrfViz.Said, skills: string[]][] = [
  [t('rl_recycling.mission.tasks'), ['recycle']],
  [t('rl_recycling.mission.recycling_steps'), ['place']],
  [t('rl_recycling.mission.arm'), ['track', 'drive_track', 'grip_check']],
  [t('rl_recycling.mission.arm_poses'), ['pose']],
  [t('rl_recycling.mission.arm_actions'), ['look_around', 'action', 'reorder_depth', 'pick_depth', 'bin_place']],
  [t('rl_recycling.mission.driving'), ['goto', 'home', 'approach', 'approach_fine', 'bin_approach', 'bin_close']],
  [t('rl_recycling.mission.perception'), ['remember']],
  [t('rl_recycling.mission.other'), []],
];

export default (w: SrfViz.Host['window']) => {
  const tagName = 'rl-recycling-skills';
  if (w.customElements.get(tagName)) return tagName;
  const element = elementOf(w.document);

  @elementDefine(tagName, { window: w })
  class SkillsImpl extends w.HTMLElement implements Skills {
    runner!: SkillRunner;
    book!: MarkerBook;
    @query('.states') private states!: HTMLElement | null;
    @query('.resources') private resources!: HTMLElement;
    @query('.run') private run!: HTMLElement;
    @query('.reply') private reply!: HTMLElement;
    private status: SkillStatus | null = null;
    // 한 번 만들고 고친다 — 1 초마다 새로 그리면 누르던 버튼이 사라진다
    private readonly rows = new Map<string, Record<'lamp' | 'text' | 'result' | 'more' | 'halt', HTMLElement>>();
    private readonly buttons = new Map<string, HTMLButtonElement>();
    private readonly places = element('input', 'goto');
    private readonly names = element('datalist');

    @onConnectedBody
    render() {
      return `
        <style>
          rl-recycling-skills { display: flex; flex-direction: column; gap: 6px; padding: 6px; min-width: 0; }
          rl-recycling-skills .head { font-size: 11px; letter-spacing: 0.04em; margin-top: 4px; }
          rl-recycling-skills .resources { font-size: 11px; }
          rl-recycling-skills button { white-space: nowrap; }
          rl-recycling-skills .states { display: flex; flex-direction: column; gap: 4px; }
          rl-recycling-skills .skill { display: flex; flex-direction: column; gap: 2px; border-left: 3px solid #253042; padding-left: 6px; }
          rl-recycling-skills .skill > .now { display: flex; align-items: flex-start; gap: 6px; }
          rl-recycling-skills .lamp { display: inline-block; width: 10px; height: 10px; border-radius: 50%; flex: none; margin-top: 5px; }
          rl-recycling-skills .text { flex: 1; min-width: 0; overflow-wrap: anywhere; }
          rl-recycling-skills pre { margin: 0; font-size: 11px; white-space: pre-wrap; max-height: 160px; overflow: auto; }
          rl-recycling-skills .run { display: flex; flex-direction: column; gap: 6px; }
          rl-recycling-skills .group { display: flex; align-items: flex-start; gap: 6px; }
          rl-recycling-skills .group[hidden] { display: none; }
          rl-recycling-skills .group > .name { flex: none; width: 84px; font-size: 11px; padding-top: 6px; }
          rl-recycling-skills .group > .buttons { display: flex; flex-wrap: wrap; gap: 6px; flex: 1; min-width: 0; }
          rl-recycling-skills .busy { box-shadow: inset 0 2px 6px rgba(0, 0, 0, 0.6); filter: brightness(0.8); }
          rl-recycling-skills .refused { opacity: 0.45; }
          rl-recycling-skills .goto { width: 150px; }
        </style>
        <div class="muted head">${t('rl_recycling.mission.skills_state_now')}</div>
        <div class="states"></div>
        <div class="muted resources">${t('rl_recycling.mission.resources')}</div>
        <div class="muted head">${t('rl_recycling.mission.run_a_skill')}</div>
        <div class="run">${GROUPS.map(([name]) => `<div class="group" hidden><div class="muted name">${name}</div><div class="buttons"></div></div>`).join('')}</div>
        <div class="reply"></div>
        <button type="button" class="stop-all danger">${t('rl_recycling.mission.stop_all')}</button>
      `;
    }

    @onConnectedAfter
    start() {
      // 이동 스킬 목표: "x, y[, yaw°]" 또는 지도 마커 이름 (목록에서 고른다). 비우면 미션 마커 탭 [목표 찍기] 자리
      this.names.id = 'mission-goto-markers';
      this.places.setAttribute('list', this.names.id);
      say(this.places, t('rl_recycling.mission.x_y_yaw_or_a'), 'placeholder');
      say(this.places, t('rl_recycling.mission.goal_of_the_drive_skill'), 'title');
      this.places.addEventListener('focus', () => this.names.replaceChildren(...this.book.markers.map(({ name }) => Object.assign(element('option'), { value: name }))));
      if (this.status) this.show(this.status);
    }

    tell(text: SrfViz.Said, level = '') { setLevel(this.reply, text, level); }

    forget() { this.places.value = ''; }

    @eventClickDelegateLight('.stop-all')
    onStopAll() { this.runner.stopAll(); }

    private rowOf(name: string) {
      const kept = this.rows.get(name);
      if (kept) return kept;
      const row = element('div', 'skill'), now = element('div', 'now'), lamp = element('span', 'lamp'), text = element('span', 'text'), result = element('pre');
      result.hidden = true;
      now.append(lamp, text);
      const more = button(now, t('rl_recycling.mission.result'), () => { result.hidden = !result.hidden; });
      const halt = button(now, t('rl_recycling.common.stop'), () => this.runner.stop(name), 'danger');
      row.append(now, result);
      this.states!.append(row);
      const parts = { lamp, text, result, more, halt };
      this.rows.set(name, parts);
      return parts;
    }

    private buttonOf(key: string, skill: string, label: string, goal: () => Goal | null) {
      const kept = this.buttons.get(key);
      if (kept) return kept;
      const at = GROUPS.findIndex(([, skills]) => skills.includes(skill)), group = this.run.children[at < 0 ? GROUPS.length - 1 : at] as HTMLElement;
      group.hidden = false;
      const made = button(group.querySelector('.buttons')!, label, () => this.runner.start(goal(), label), 'primary');
      if (key === 'goto') made.after(this.places, this.names);
      this.buttons.set(key, made);
      return made;
    }

    show(status: SkillStatus) {
      this.status = status;
      if (!this.states) return;  // the panel was not opened yet: start() shows it
      const { now, skills = [], poses = [], actions = [], resources = {} } = status;
      for (const skill of skills) {
        const { name, title, state, since, detail, uses = [], continuous, blocked, result } = skill, busy = state === BUSY, row = this.rowOf(name);
        const [word, lamp] = STATE[state] ?? [state, '#5b6473'], took = busy && Number.isFinite(now - since) ? ` ${Math.max(0, now - since).toFixed(0)} s` : '';
        row.lamp.style.background = lamp;
        say(row.text, t((tr) => `${title} · ${tr(word)}${took}${detail ? ` — ${detail}` : ''}`));
        say(row.text, t((tr) => `${name} · ${tr('rl_recycling.mission.uses', uses.join(' · ') || tr('rl_recycling.mission.nothing'))}${continuous ? ` · ${tr('rl_recycling.mission.keeps_running')}` : ''}${detail ? `\n${detail}` : ''}`), 'title');
        const told = result && Object.keys(result).length > 0;
        row.more.hidden = !told;
        if (told) row.result.textContent = JSON.stringify(result, null, 2);
        row.halt.hidden = !busy;
        const each = name === 'pose' ? poses : name === 'action' ? actions : null;  // 자세 · 팔 행동 (manipulator.json) 은 하나하나마다
        const goals: [key: string, label: string, goal: () => Goal | null][] = each ? each.map((one) => [`${name}:${one.name}`, one.title, () => ({ skill: name, name: one.name })])
          : [[name, title, () => (name === 'goto' ? this.runner.gotoGoal(this.places.value) : { skill: name })]];
        if (each) for (const [key, old] of this.buttons) if (key.startsWith(`${name}:`) && !goals.some(([kept]) => kept === key)) old.remove(), this.buttons.delete(key);  // 목록에서 빠진 것
        for (const [key, label, goal] of goals) {
          const one = this.buttonOf(key, name, label, goal);
          one.classList.toggle('busy', busy);
          one.classList.toggle('refused', !busy && !!blocked);
          say(one, busy ? t('rl_recycling.mission.in_use_stop_it_with', title) : blocked ? t('rl_recycling.mission.cannot_be_used', blocked) : t((tr) => `${title} (${uses.join(' · ') || tr('rl_recycling.mission.uses_nothing')})`), 'title');
        }
      }
      const held = Object.entries(resources).map(([what, who]) => `${what} ← ${who}`).join(' · ');
      say(this.resources, t('rl_recycling.mission.resources_2', held || t('rl_recycling.mission.all_free')));
    }
  }

  return tagName;
};
