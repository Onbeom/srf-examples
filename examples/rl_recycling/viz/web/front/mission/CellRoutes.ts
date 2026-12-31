import { t } from 'srf-viz/i18n';
import type { Layers } from './Layers.ts';
import type { MarkerBook } from './MarkerBook.ts';
import { areaOf, searchPoints, yawOf, type CellPath, type Place, type Preview } from './markers.ts';
import type { MissionHost, Tell } from './MissionHost.ts';

const none = { cells: [], gates: [], waypoints: [] };
const failed = (error: Error): CellPath => ({ ok: false, error: error.message, ...none });

/** The ways over the cells and gates (nav_cell_planner): planned, previewed, driven and stopped */
export class CellRoutes {
  /** [목표 찍기] 로 찍은 셀 이동의 목표 */
  target: Place | null = null;
  cellPlan: CellPath | null = null;
  /** 탐색 점을 도는 길 */
  searchPreview: Preview | null = null;
  /** 내가 찍은 시작 → 끝 */
  goalPreview: Preview | null = null;
  private hiddenPlan?: SrfViz.Messages[9];  // [지우기] 한 Nav2 plan · 예상 경로 계산이 낸 plan
  private quietUntil = 0;     // 이때까지 오는 plan 은 예상 경로 계산 것
  private routeKey = '';
  private routeTimer = 0;

  /** changed: draw again */
  constructor(private readonly host: MissionHost, private readonly book: MarkerBook, private readonly layers: Layers, private readonly tell: Tell, private readonly changed: () => void) {}

  /** Nav2 planner 가 마지막으로 낸 경로, 지웠으면 없다 */
  get plan() {
    const plan = this.host.latest('plan');
    return plan === this.hiddenPlan ? undefined : plan;
  }

  /** a plan came. 예상 경로 계산이 낸 plan 은 로봇 경로가 아니다 */
  heardPlan() {
    if (Date.now() < this.quietUntil) this.hiddenPlan = this.host.latest('plan');
    this.changed();
  }

  // 탐색 경로는 늘 bt_navigator 예상 경로로: 탐색 점·셀·게이트가 바뀌면 다시 뽑는다
  followMarkers() {
    const points = searchPoints(this.book.markers), key = JSON.stringify([points.map(({ pose }) => pose), this.book.zones.filter(areaOf).map(({ name, pose, size, polygon }) => [name, pose, size, polygon])]);
    if (key === this.routeKey || !points.length) return;
    this.routeKey = key;
    const { window } = this.host;
    window.clearTimeout(this.routeTimer);
    this.routeTimer = window.setTimeout(() => this.previewRoute(), 400);  // 점을 이어 찍는 동안 몰아서 한 번
  }

  showRoute() {
    this.layers.show('search_path', 'search_wp', 'search');
    this.previewRoute();
  }

  async driveRoute() {
    const poses = this.route();
    if (!poses.length) return;
    const reply = await this.ofThisRobot(this.host.callService('nav_cell/goto', { poses }));
    if (!reply) return;
    this.tell(!reply.ok ? t('rl_recycling.mission.search_route_failed', reply.error) : reply.accepted ? t('rl_recycling.mission.driving_the_search_route_places', poses.length) : t('rl_recycling.mission.bt_navigator_refused_it'), reply.ok && reply.accepted ? 'ok' : 'bad');
  }

  /** Nav2 와 셀 이동을 멈춘다 */
  stop() {
    this.host.cancelGoal('nav/cancel').catch(() => {});
    this.host.callService('nav_cell/cancel', {}).catch(() => {});
    this.tell(t('rl_recycling.mission.nav2_stopped'));
  }

  async drive() {
    if (!this.target) { this.tell(t('rl_recycling.mission.set_a_goal_first_with'), 'warn'); return; }
    const reply = await this.ofThisRobot(this.host.callService('nav_cell/goto', this.target));
    if (!reply) return;
    if (reply.ok) this.cellPlan = reply;
    this.tell(reply.ok ? (reply.accepted ? t('rl_recycling.mission.driving_the_cell_path', reply.cells.join(' → ')) : t('rl_recycling.mission.nav2_refused_it')) : t('rl_recycling.mission.cell_path_failed', reply.error), reply.ok && reply.accepted ? 'ok' : 'bad');
    this.changed();
  }

  /** the drawings of the paths. 로봇은 그대로다 */
  clear() {
    this.goalPreview = this.cellPlan = null;
    this.hiddenPlan = this.host.latest('plan');
    this.changed();
  }

  /** another robot is looked at: nothing of the one before goes to it */
  forget() {
    this.host.window.clearTimeout(this.routeTimer);
    this.routeKey = '';
    this.quietUntil = 0;
    this.target = this.cellPlan = this.searchPreview = this.goalPreview = null;
    this.changed();
  }

  /** null = another robot was chosen meanwhile: 늦게 온 앞 로봇의 답은 버린다 */
  private async ofThisRobot(answer: Promise<CellPath>) {
    const asked = this.host.reference(), reply = await answer.catch(failed);
    return this.host.reference() === asked ? reply : null;
  }

  private route(): Place[] {
    const poses = searchPoints(this.book.markers).map(({ pose }) => ({ x: pose.position.x, y: pose.position.y, yaw: yawOf(pose.orientation) }));
    if (!poses.length) this.tell(t('rl_recycling.mission.no_search_points_add_them'), 'warn');
    return poses;
  }

  // 예상 경로는 bt_navigator 가 계산한다: 그동안 오는 plan 은 로봇의 것이 아니다 (끝난 뒤 늦게 오는 것까지)
  private async preview(what: { poses: Place[] } | { start: Place; goal: Place }) {
    this.quietUntil = Date.now() + 60000;
    const reply = await this.ofThisRobot(this.host.callService('nav_cell/preview', what));
    if (reply) this.quietUntil = Date.now() + 1500;
    return reply;
  }

  // 탐색 점을 1번부터 도는 예상 경로
  private async previewRoute() {
    const poses = this.route();
    if (!poses.length) return;
    const reply = await this.preview({ poses });
    if (!reply) return;
    this.searchPreview = reply.ok ? { ...reply, start: poses[0] } : null;
    this.showPreview(reply, t('rl_recycling.mission.search_route_places', poses.length));
  }

  async previewCells(start: Place, goal: Place) {
    this.layers.show('goal_path', 'goal_wp');
    this.tell(t('rl_recycling.mission.finding_the_path'), 'warn');
    const reply = await this.preview({ start, goal });
    if (!reply) return;
    this.goalPreview = reply.ok ? { ...reply, start } : null;
    this.showPreview(reply, t('rl_recycling.mission.cells', reply.cells?.join(' → ')));
  }

  // 결과 한 줄: bt_navigator 경로 길이 · 웨이포인트 수, 막혔으면 어느 구간에서 왜
  private showPreview({ ok, error, path = [], path_error, blocked, waypoints }: CellPath, what: SrfViz.Said) {
    const length = path.reduce((sum, [x, y], i) => (i ? sum + Math.hypot(x - path[i - 1][0], y - path[i - 1][1]) : 0), 0);
    if (!ok) this.tell(t('rl_recycling.mission.path_preview_failed', error), 'bad');
    else this.tell(t((tr) => `${tr(what)} · ${blocked ? tr('rl_recycling.mission.blocked_red_dashes_make_the', path_error) : tr('rl_recycling.mission.waypoints_path_of_bt_navigator', waypoints.length, length.toFixed(2))}`), blocked ? 'bad' : 'ok');
    this.changed();
  }

  // 목표 → 지나는 셀·게이트 · 웨이포인트. 가기는 노드가 navigate_through_poses 로 보낸다
  async planCells(target: Place) {
    this.target = target;
    const reply = await this.ofThisRobot(this.host.callService('nav_cell/plan', target));
    if (!reply) return;
    this.cellPlan = reply.ok ? reply : null;
    this.tell(reply.ok ? t((tr) => `${tr('rl_recycling.mission.cell_path', reply.cells.join(' → '))}${reply.gates.length ? ` (${tr('rl_recycling.mission.gates', reply.gates.join(', '))})` : ''} · [${tr('rl_recycling.mission.drive_the_cell_path')}]`)
      : t('rl_recycling.mission.cell_path_failed', reply.error), reply.ok ? 'ok' : 'bad');
    this.changed();
  }
}
