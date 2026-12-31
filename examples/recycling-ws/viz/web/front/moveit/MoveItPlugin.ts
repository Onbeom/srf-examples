import { t } from 'srf-viz/i18n';
import { parseFields } from 'srf-viz/util';
import { Goals } from './Goals.ts';
import defineMoveIt, { type MoveIt } from './MoveIt.ts';
import type { MoveItHost } from './MoveItHost.ts';
import { Target } from './Target.ts';
import defineMoveItView, { type MoveItView } from './view/MoveItView.ts';

/** MoveIt 패널과 가운데 'MoveIt' 탭. 패널은 가려져 있어도 듣는다: 탭에서 끌 때 목표 · 계획기가 맞아야 한다 */
export class MoveItPlugin implements SrfViz.PluginDefinition {
  readonly main: SrfViz.PluginMain<MoveItView>;
  readonly menu: SrfViz.PluginMenu<MoveIt>;

  constructor(private readonly host: MoveItHost) {
    const { window } = host;
    // 토픽 목록에 MoveIt 것으로 보인다. 이미 gateway 가 구독 중이면 다시 구독하지 않는다
    host.registerTopic({ name: 'moveit_target_pose', kind: 12, source: 'MoveIt' }).catch(() => {});
    host.registerTopic({ name: 'moveit_arm', kind: 9, source: 'MoveIt' }).catch(() => {});
    host.registerTopic({ name: 'moveit_path', kind: 9, source: 'MoveIt' }).catch(() => {});
    const panel = window.document.createElement(defineMoveIt(window)) as MoveIt;
    const target = new Target((field) => panel.showField(field)), goals = new Goals(host, target, (text, level) => panel.tell('status', text, level));
    Object.assign(panel, { target, goals });
    const view = Object.assign(window.document.createElement(defineMoveItView(window)) as MoveItView, { host, target, goals, panel, armOrigin: host.urdfArmOrigin() });
    this.main = { title: 'MoveIt', tools: true, factory: view, connected: () => view.run(), disconnected: () => view.pause() };
    this.menu = { title: 'MoveIt', factory: panel };
    this.listen(panel, target, goals);
  }

  private listen(panel: MoveIt, target: Target, goals: Goals) {
    const { host } = this;
    host.subscribe('moveit_status', ({ data }) => {
      const text = data || '-';
      // 위치는 가까운데 pitch만 안 맞는 경우가 많다 — 4DOF wrist 한계.
      const ik = /IK out of reach \(pos err ([\d.]+) m, pitch err ([\d.]+)°\)/.exec(text);
      const close = ik && Number(ik[1]) < 0.06 && Number(ik[2]) > 1;
      const said = (tr: (words: string) => string) => text.split(/(: | \(|\)|\n| → | \/ )/).map((piece, i) => (i % 2 ? piece : tr(piece))).join('');  // the robot says it in English
      panel.tell('status', t((tr) => `${said(tr)}${close ? ` — ${tr('recycling-ws.moveit.position_reached_pose_pitch_limit_lower_the_pitch_or_pick_a')}` : ''}`), /fail|error|reject|abort/i.test(text) ? 'bad' : /\b(ok|done|succeeded|ready)\b/i.test(text) ? 'ok' : 'warn');
    });
    host.subscribe('moveit/planner_list', ({ data }) => { goals.planner.take(data); panel.showChoice('planner'); });
    host.subscribe('moveit/controller_list', ({ data }) => { goals.controller.take(data); panel.showChoice('controller'); });
    host.subscribe('moveit_state', ({ data }) => {
      const now = parseFields(data), tcp = now.get('tcp') || '-', pitch = now.get('pitch') || '-', grip = now.get('grip') || '-';
      const points = Number(now.get('points') || 0), executing = now.get('executing') === '1', planned = now.get('has_plan') === '1';
      panel.tell('state', `tcp ${tcp} · pitch ${pitch}° · grip ${grip} mm · points ${points}${executing ? ' · executing' : planned ? ' · plan ready' : ''}`, executing ? 'warn' : planned ? 'ok' : '');
      panel.showTrajectory({ points, index: Number(now.get('index') || 0), locked: executing || !planned || points <= 1 });
      target.heard(tcp, pitch, grip);
    });
  }
}
