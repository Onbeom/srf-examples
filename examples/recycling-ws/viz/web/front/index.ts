import { t } from 'srf-viz/i18n';
import { addGraspTarget } from './grasp_target.ts';
import defineManipulator, { type Manipulator } from './Manipulator.ts';
import defineMissionMap, { type MissionMap } from './MissionMap.ts';
import defineMoveIt, { type MoveIt } from './MoveIt.ts';
import { moveitView } from './moveit_view.ts';
import defineRecycle, { type Recycle } from './Recycle.ts';
import defineSkills, { type Skills } from './Skills.ts';
import defineVla, { type Vla } from './Vla.ts';

/** The element with its host: it starts by itself once it is on the page */
const made = <T extends HTMLElement & { host: SrfViz.Host }>(define: (w: Window) => string, host: T['host']) => Object.assign(document.createElement(define(window)) as T, { host });

export const plugins = {
  // MoveIt 패널과 가운데 'MoveIt' 탭
  moveit(host: MoveIt['host']) {
    // 토픽 목록에 MoveIt 것으로 보인다. 이미 gateway 가 구독 중이면 다시 구독하지 않는다
    host.registerTopic({ name: 'moveit_target_pose', kind: 12, source: 'MoveIt' }).catch(() => {});
    host.registerTopic({ name: 'moveit_arm', kind: 9, source: 'MoveIt' }).catch(() => {});
    host.registerTopic({ name: 'moveit_path', kind: 9, source: 'MoveIt' }).catch(() => {});
    const panel = made<MoveIt>(defineMoveIt, host);
    moveitView(host, panel);
    host.addPanel('MoveIt').append(panel);
  },
  manipulator(host: Manipulator['host']) {
    host.addPanel('Manipulator').append(made<Manipulator>(defineManipulator, host));
  },
  // 분리수거 패널: 시작 · 중지와 미션 정책, 3D 화면의 집을 물체
  recycle(host: Recycle['host'] & Parameters<typeof addGraspTarget>[0]) {
    addGraspTarget(host);
    host.addPanel(t('recycling-ws.recycle.recycling')).append(made<Recycle>(defineRecycle, host));
  },
  // 미션 패널 (스킬) 과 가운데 '미션 마커' 탭 (지도에 경기장 설정을 찍는다)
  mission(host: Skills['host'] & MissionMap['host']) {
    const map = made<MissionMap>(defineMissionMap, host);
    host.addPanel(t('recycling-ws.mission.mission')).append(Object.assign(made<Skills>(defineSkills, host), { map }));
    host.addView({ id: 'mission_marker', title: t('recycling-ws.mission.mission_markers') }).panel.append(map);
  },
  vla(host: Vla['host']) {
    host.addPanel('VLA').append(made<Vla>(defineVla, host));
  },
};
