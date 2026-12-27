import { t } from '../i18n.js';
import { button, buttonRow, row, select, setLevel } from './util.js';
import { vlaRows } from './vla.js';

// 분리수거 탭: mission_manager 노드 (engine/nodes/mission/mission_manager_node.hpp, docs/mission.md)
//   명령 셋: 분리수거 · 중지 · 중지하고 처음 위치로. 물체 검출 (object_detector) 은 PC 의 object-detector 가 한다. 브라우저는 srf action 을 직접 못 부르므로 viz-web RPC (recycle/start|stop) 를 거친다.

const STATE = { idle: [t('recycling-ws.recycle.idle'), ''], running: [t('recycling-ws.recycle.running'), 'warn'], done: [t('recycling-ws.mission.done'), 'ok'], failed: [t('recycling-ws.mission.failed'), 'bad'], stopped: [t('recycling-ws.recycle.stopped'), 'warn'] };

// 시뮬레이터가 알려 주는 집을 물체 (sim_graspable) 를 3D 에 표시 (srf-viz 코어에서 옮겨 왔다)
// ---- srf-viz 코어 app.js 에서 옮긴 그리기 함수가 그대로 돌게, 코어의 전역 이름을 host 로 잇는다 ----
let host = null;
let context3d = null, project3d = null;
const topic = (name) => host.latest(name);
const frameTransform = (...args) => host.frameTransform(...args);
function bindHost(viewerHost) {
  host = viewerHost;
}
const in3d = (draw) => (ctx, info) => {
  context3d = ctx;
  project3d = info.project3d;
  draw();
};

function draw3dGraspTarget() {
  const path = topic('sim_graspable');
  if (!path || !path.poses || path.poses.length === 0) return;
  const pose = path.poses[0].pose;
  if (!pose || !pose.position) return;
  const frame = frameTransform(path.header.frame);
  if (!frame) return;
  const c = Math.cos(frame.yaw);
  const s = Math.sin(frame.yaw);
  const wx = frame.x + c * pose.position.x - s * pose.position.y;
  const wy = frame.y + s * pose.position.x + c * pose.position.y;
  const wz = pose.position.z;
  const center = project3d(wx, wy, Math.max(0.008, wz));
  if (!center) return;
  const ring = [];
  const r = 0.028;
  for (let i = 0; i <= 24; ++i) {
    const a = (i / 24) * Math.PI * 2;
    const p = project3d(wx + Math.cos(a) * r, wy + Math.sin(a) * r,
                        Math.max(0.008, wz));
    if (!p) return;
    ring.push(p);
  }
  context3d.beginPath();
  context3d.moveTo(ring[0].x, ring[0].y);
  for (const p of ring.slice(1)) context3d.lineTo(p.x, p.y);
  context3d.closePath();
  context3d.fillStyle = 'rgba(255, 220, 90, 0.18)';
  context3d.fill();
  context3d.strokeStyle = 'rgba(255, 220, 90, 0.95)';
  context3d.lineWidth = 2;
  context3d.stroke();
  const base = project3d(wx, wy, 0.008);
  if (base) {
    context3d.strokeStyle = 'rgba(255, 220, 90, 0.55)';
    context3d.lineWidth = 1;
    context3d.beginPath();
    context3d.moveTo(base.x, base.y);
    context3d.lineTo(center.x, center.y);
    context3d.stroke();
  }
  context3d.fillStyle = '#ffe178';
  context3d.beginPath();
  context3d.arc(center.x, center.y, 3, 0, Math.PI * 2);
  context3d.fill();
  context3d.fillStyle = '#ffe178';
  context3d.font = '11px system-ui';
  context3d.fillText('grasp', center.x + 6, center.y - 6);
}

function addGraspTargetDisplay(viewerHost) {
  bindHost(viewerHost);
  host.addOverlay({ order3d: 25, draw3d: in3d(draw3dGraspTarget) });
}

export function init(host) {
  addGraspTargetDisplay(host);
  const body = host.addPanel(t('recycling-ws.recycle.recycling'));
  const tidy = (node) => { node.style.whiteSpace = 'nowrap'; node.style.flex = '1 0 auto'; return node; };
  const controls = buttonRow(body);
  tidy(button(controls, t('recycling-ws.recycle.recycling'), () => start('분리수거해'), 'primary')).title = t('recycling-ws.recycle.recycle_in_each_cell_go_to_the_nearest_shape_marker_first_ch');  tidy(button(controls, t('recycling-ws.mission.stop'), async () => {
    try {
      const result = await host.rpc('recycle/stop', {});
      setLevel(reply, result.success ? t('recycling-ws.recycle.stop_request') : t((tr) => `${tr('recycling-ws.mission.stop')}: ${result.message}`), result.success ? 'warn' : 'bad');
    } catch (error) {
      setLevel(reply, t((tr) => `${tr('recycling-ws.recycle.rpc_failed')}: ${error.message}`), 'bad');
    }
  }, 'danger')).title = t('recycling-ws.recycle.stop_the_running_mission_stops_where_it_is');
  tidy(button(controls, t('recycling-ws.recycle.stop_and_go_back_to_start'), () => start('중지하고 처음위치로'))).title = t('recycling-ws.recycle.stop_the_running_mission_and_go_to_the_start_spot_robot_home');

  // 미션 정책 (artifacts/srf_recycling_ws/configs/policy/mission/*.yaml — 로봇이 recycle/policies 로 알려 준다) · VLA 실패 시 (pick.vla.fallback 덮어쓰기)
  //   명령 문장에 " policy=이름 fallback=on|off" 를 붙인다 (mission_manager run)
  const policySelect = select(row(body, t('recycling-ws.recycle.mission_policy')));
  const fallbackSelect = select(row(body, t('recycling-ws.recycle.on_vla_failure')), [{ value: 'policy', label: t('recycling-ws.recycle.as_the_policy_says') }, { value: 'on', label: t('recycling-ws.recycle.script_pick_fallback') }, { value: 'off', label: t('recycling-ws.recycle.hand_over') }]);
  policySelect.title = t('recycling-ws.recycle.mission_policy_file_for_the_recycling_command_artifacts_srf');
  fallbackSelect.title = t('recycling-ws.recycle.if_vla_fails_to_pick_retry_with_script_pick_from_lock_on_or');
  fallbackSelect.value = 'policy';  // 열 때마다 정책대로 (브라우저에 기억하지 않는다 — 사용자 2026-12-09)
  let policies = [];
  const chosen = () => policies.find((p) => p.name === policySelect.value);
  const loadPolicies = async () => {
    try {
      const r = await host.rpc('recycle/policies', {});
      if (!Array.isArray(r.policies)) return;
      policies = r.policies;
      const keep = policySelect.value || r.default;  // 처음엔 로봇 시작 정책 (default — VLA 끔)
      policySelect.replaceChildren(...policies.map((p) => new Option(`${p.name}${p.vla ? ' (VLA)' : ''}${p.name === r.default ? t((tr) => ` · ${tr('recycling-ws.recycle.start_policy')}`) : ''}`, p.name)));
      policySelect.value = policies.some((p) => p.name === keep) ? keep : r.default;
      vla.refresh();
    } catch { /* 로봇이 아직 안 붙었다 — 다음에 다시 */ }
  };
  policySelect.addEventListener('change', () => vla.refresh());
  fallbackSelect.addEventListener('change', () => vla.refresh());
  const reply = row(body, t('recycling-ws.recycle.reply'));
  const stateRow = row(body, t('recycling-ws.recycle.status'));
  const detailRow = row(body, t('recycling-ws.recycle.details'));

  // VLA (vla.js vlaRows — VLA 패널과 같은 것): 고른 정책이 VLA 를 쓰나 · 그 정책의 서버 · 모델 · 마지막 · 요청 · 통계 · 응답
  const vla = vlaRows(host, body, {
    url: () => chosen()?.url || null,
    off: () => !chosen()?.vla,  // 이 정책은 VLA 를 안 쓴다
    idle: () => {
      const p = chosen();
      if (!p) return ['-', ''];
      const fb = fallbackSelect.value === 'policy' ? p.fallback : fallbackSelect.value === 'on';
      return p.vla ? [t((tr) => `${tr('recycling-ws.recycle.on_policy')} ${p.name} · ${tr('recycling-ws.recycle.if_it_fails')} ${fb ? t('recycling-ws.recycle.script_pick') : t('recycling-ws.recycle.hand_over')}`), 'ok'] : [t((tr) => `${tr('recycling-ws.recycle.off_policy')} ${p.name} — ${tr('recycling-ws.recycle.script_pick_2')}`), ''];
    },
  });
  setInterval(() => { if (!policies.length) loadPolicies(); }, 3000);
  loadPolicies();

  async function start(command) {
    const p = chosen();
    const text = `${command}${p ? ` policy=${p.name}` : ''}${p && p.vla && fallbackSelect.value !== 'policy' ? ` fallback=${fallbackSelect.value}` : ''}`;
    setLevel(reply, t((tr) => `${tr('recycling-ws.mission.sending')}: ${text}`), 'warn');
    try {
      const result = await host.rpc('recycle/start', { text });
      setLevel(reply, result.accepted ? t((tr) => `${tr('recycling-ws.recycle.accepted')}: ${text}`) : t((tr) => `${tr('recycling-ws.mission.refused')}: ${result.error || t('recycling-ws.mission.unknown')}`), result.accepted ? 'ok' : 'bad');
    } catch (error) {
      setLevel(reply, t((tr) => `${tr('recycling-ws.recycle.rpc_failed')}: ${error.message}`), 'bad');
    }
  }

  host.onTopic('recycle/status', (message) => {
    let s;
    try { s = JSON.parse(message.data); } catch { return; }
    const [text, level] = STATE[s.state] || [s.state, ''];
    const phase = s.phase ? ` · [${s.phase}${s.target ? ` ${s.target}` : ''}]` : '';  // search 이동 · 탐색 · 대상 이동 · lockon 접근 · pick · picked · bin 이동 · bin 접근 · place · 귀환
    setLevel(stateRow, `${text}${s.command ? ` · ${s.command}` : ''}${phase}`, level);
    setLevel(detailRow, s.detail || '-');
  });
}
