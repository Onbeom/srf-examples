import { t } from 'srf-viz/i18n';
import { RecycleAction } from '../recycle/RecycleAction.ts';
import type { CellRoutes } from './CellRoutes.ts';
import type { MarkerBook } from './MarkerBook.ts';
import type { Goal, MissionHost, Tell } from './MissionHost.ts';
import type { Skill, SkillStatus } from './Skill.ts';

/** Starts and stops the skills. 시작은 액션 recycle/start {skill, …} · 스킬 하나 중지는 서비스 skills/stop · [모두 중지] 는 그 액션의 취소 recycle/stop */
export class SkillRunner {
  private skills = new Map<string, Skill>();
  private readonly action: RecycleAction;

  constructor(private readonly host: MissionHost, private readonly book: MarkerBook, private readonly routes: CellRoutes, private readonly tell: Tell) { this.action = new RecycleAction(host, tell); }

  hear({ skills = [] }: SkillStatus) { this.skills = new Map(skills.map((skill) => [skill.name, skill])); }

  async start(goal: Goal | null, label: string) {
    if (!goal) return;
    this.tell(t((tr) => `${tr('recycling-ws.mission.sending')}: ${label}`), 'warn');
    const { accepted, error } = await this.action.start(goal, label).catch((failed: Error) => ({ accepted: false, error: failed.message }));
    this.tell(accepted ? t((tr) => `${tr('recycling-ws.mission.start')}: ${label}`) : t((tr) => `${tr('recycling-ws.mission.refused')}: ${this.skills.get(goal.skill)?.blocked || error || tr('recycling-ws.mission.unknown')}`), accepted ? 'ok' : 'bad');
  }

  async stop(skill: string) {
    const { ok, message } = await this.host.callService('skills/stop', { skill }).catch((failed: Error) => ({ ok: false, message: failed.message }));
    this.tell(message || t('recycling-ws.mission.stop'), ok ? 'warn' : 'bad');
  }

  async stopAll() {
    const { success, message } = await this.action.stop().catch((failed: Error) => ({ success: false, message: failed.message }));
    this.tell(success ? t('recycling-ws.mission.stop_all_request') : t((tr) => `${tr('recycling-ws.mission.stop')}: ${message}`), success ? 'warn' : 'bad');
  }

  /** 이동 스킬 목표: "x, y[, yaw°]" 또는 지도 마커 이름. 비우면 미션 마커 탭 [목표 찍기] 자리 */
  gotoGoal(place: string): Goal | null {
    const text = place.trim(), { markers } = this.book, { target } = this.routes;
    if (!text && target) return { skill: 'goto', ...target };
    const n = text.split(/[\s,]+/).map(Number);
    if (n.length >= 2 && n.length <= 3 && n.every(Number.isFinite)) return { skill: 'goto', x: n[0], y: n[1], ...(n.length === 3 ? { yaw: n[2] * Math.PI / 180 } : {}) };
    if (markers.some(({ name }) => name === text)) return { skill: 'goto', marker: text };
    this.tell(t('recycling-ws.mission.move_enter_x_y_or_a_map_marker_name_or_use_set_goal_on_the_m'), 'bad');
    return null;
  }
}
