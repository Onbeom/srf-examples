import { t } from 'srf-viz/i18n';
import { CellRoutes } from './CellRoutes.ts';
import { Layers } from './Layers.ts';
import { MarkerBook } from './MarkerBook.ts';
import type { MissionHost } from './MissionHost.ts';
import defineMissionMap, { type MissionMap } from './MissionMap.ts';
import type { SkillStatus } from './Skill.ts';
import { SkillRunner } from './SkillRunner.ts';
import defineSkills, { type Skills } from './Skills.ts';

/** 미션 패널 (스킬) 과 가운데 '미션 마커' 탭 (지도에 경기장 설정을 찍는다). 탭을 안 열었어도 마커를 듣는다: 이동 스킬이 그 이름으로 간다 */
export class MissionPlugin implements SrfViz.PluginDefinition {
  readonly main: SrfViz.PluginMain<MissionMap>;
  readonly menu: SrfViz.PluginMenu<Skills>;

  constructor(private readonly host: MissionHost) {
    const { window } = host, { document } = window;
    const map = document.createElement(defineMissionMap(window)) as MissionMap, skills = document.createElement(defineSkills(window)) as Skills;
    const tell = map.tell.bind(map), draw = () => map.draw();
    const book = new MarkerBook(host, tell), layers = new Layers(host.router, (layer, on) => map.showLayer(layer, on));
    const routes = new CellRoutes(host, book, layers, tell, draw), runner = new SkillRunner(host, book, routes, (text, level) => skills.tell(text, level));
    Object.assign(map, { book, routes, layers, grid: () => host.latest('map'), robot: () => host.robotPose() });
    Object.assign(skills, { runner, book });
    this.main = { id: 'mission_marker', title: t('rl_recycling.mission.mission_markers'), factory: map };
    this.menu = { title: t('rl_recycling.mission.mission'), factory: skills };
    host.subscribe('map', draw);
    host.app.observeMessage('viz:lang-changed').subscribe(draw);  // 캔버스의 글
    host.subscribe('plan', () => routes.heardPlan());
    host.subscribe('map_markers', (message) => {
      if (!message) return;
      book.take(message);
      map.showBook();
      if (!map.picking?.preview) routes.followMarkers();
    });
    // 앞 로봇의 좌표가 새 로봇으로 가지 않게. 새 로봇의 마커는 이 뒤에 다시 온다
    host.references.subscribe(() => {
      book.take({ zones: [], markers: [] });
      routes.forget();
      map.forget();
      skills.forget();
    });
    this.hearSkills(skills, runner);
  }

  private hearSkills(skills: Skills, runner: SkillRunner) {
    this.host.registerTopic({ name: 'skills/status', kind: 2, qos: 'latched', source: 'Mission' }).catch(() => {});
    this.host.subscribe('skills/status', ({ data }) => {
      let status: SkillStatus;
      try { status = JSON.parse(data); } catch { return; }
      runner.hear(status);
      skills.show(status);
    }, { kind: 2, qos: 'latched' });
  }
}
