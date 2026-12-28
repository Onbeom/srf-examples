import { say, t, tr as now } from '../i18n.js';
import { element, button, buttonRow } from './util.js';

// 미션 패널 (viz 중앙 서버의 배차 · 교통 관제 — viz/nodes/dispatcher · traffic_scheduler): lessons 21 의 재배정 미션.
//   로봇이 붙으면 배차가 공유 지도 (artifacts/viz/maps) 를 넣고 출발점에서 localization 을 켠다 → 준비.
//   계획: keep (J17 을 처음 담당이 그대로) · reassign (가장 빨리 끝낼 로봇, 담당이 바뀌면 인계 초를 더한다). 시작하면 주문마다 정한 시각에 보낸다.
//   교통: 로봇마다 그래프 경로를 정점 하나씩 — 다음 정점 · 공용 구간 (C · E · D · W) 을 다른 로봇이 쓰면 기다린다.
//   미션 중에 로봇이 끊기면 그 로봇의 닿지 않은 주문을 다른 로봇에게 넘긴다 (주문 표: "받은 로봇 ← 끊긴 로봇", 받을 로봇을 기다리면 그 까닭).
// 붙어 있다가 끊긴 로봇 (5 초 넘게 소식이 없다) 은 화면 곳곳에서도 붉은 테두리다 — Apps 카드 · 대상 고르기 목록 · 2D / 3D 로봇 표 · 왼쪽 로봇 목록.
//   srf-viz 코어와 Apps 플러그인이 그리는 끊김 표시 (.dot.off · .target-dot.off · .apps-card.stale) 를 :has 로 골라 칠한다 (srf-viz 는 건드리지 않는다)
const STYLE = `
.fleet table { width: 100%; border-collapse: collapse; font-size: 12px; margin: 6px 0; }
.fleet th, .fleet td { text-align: left; padding: 2px 4px; border-bottom: 1px solid var(--line); vertical-align: top; }
.fleet th { color: var(--muted); font-weight: 500; }
.fleet .ok { color: var(--ok, #4c9); }
.fleet .bad { color: var(--danger, #e66); }
.fleet .wait { color: var(--warn, #db4); }
.fleet tr.lost { outline: 2px solid var(--danger, #e66); outline-offset: -2px; }
.apps-card.stale { border: 2px solid var(--danger, #e66); }
.target-row:has(> .target-dot.off) { outline: 2px solid var(--danger, #e66); outline-offset: -2px; border-radius: 4px; }
.view-app:has(.dot.off) { outline: 2px solid var(--danger, #e66); outline-offset: -2px; }
.app-panel > summary:has(> .dot.off) { outline: 2px solid var(--danger, #e66); outline-offset: -2px; border-radius: 4px; }
.fleet .muted { color: var(--muted); font-size: 12px; }
.fleet .controls { display: flex; gap: 6px; align-items: center; flex-wrap: wrap; margin: 4px 0; }
.fleet select, .fleet input { font: inherit; padding: 2px 4px; }
.fleet input { width: 56px; }
`;

const STATE = { waiting: t('multi-control-ws.fleet.not_connected'), map: t('multi-control-ws.fleet.sending_the_map'), ready: t('multi-control-ws.fleet.ready'), error: t('multi-control-ws.fleet.error') };
// 노드가 주는 까닭은 영어 "글: 값" 이다: 글만 번역한다
const told = (text) => { const at = text.indexOf(': '); return at < 0 ? t(text) : t((tr) => tr(text.slice(0, at)) + text.slice(at)); };

export function init(host) {
  const style = document.createElement('style');
  style.textContent = STYLE;
  document.head.append(style);

  const body = host.addPanel(t('multi-control-ws.fleet.fleet_mission'), { allApps: true });
  const root = element('div', 'fleet');
  body.append(root);

  const controls = element('div', 'controls');
  const policy = element('select');
  for (const [value, text] of [['reassign', t('multi-control-ws.fleet.reassign')], ['keep', t('multi-control-ws.fleet.keep_the_robot')]]) {
    const option = element('option', '', text);
    option.value = value;
    policy.append(option);
  }
  const handoff = element('input');
  handoff.type = 'number';
  handoff.min = '0';
  handoff.max = '60';
  handoff.value = '3';
  controls.append(policy, element('span', 'muted', t('multi-control-ws.fleet.handover_s')), handoff);
  root.append(controls);
  const actions = buttonRow(root);
  const message = element('div', 'muted');
  const robotsTable = element('table');
  const planTitle = element('div', 'muted');
  const planTable = element('table');
  const runLine = element('div');
  const handNotes = element('div', 'muted');
  root.append(message, element('div', 'muted', t('multi-control-ws.fleet.robots')), robotsTable, planTitle, planTable, handNotes, runLine);

  const params = () => ({ policy: policy.value, handoff: Number(handoff.value) || 0 });
  const answer = (text, bad = false) => {
    say(message, text);
    message.className = bad ? 'bad' : 'muted';
  };
  button(actions, t('multi-control-ws.fleet.show_the_plan'), async () => {
    const plan = await host.rpc('fleet/plan', params());
    if (plan?.error) answer(told(plan.error), true);
    else showPlan(plan, null), answer(t('multi-control-ws.fleet.plan_handover_s_j17', plan.policy, plan.handoff, plan.owner));
  });
  button(actions, t('multi-control-ws.fleet.start_the_mission'), async () => {
    const reply = await host.rpc('fleet/run', params());
    answer(reply?.ok ? t('multi-control-ws.fleet.mission_started') : reply?.error ? told(reply.error) : t('multi-control-ws.fleet.not_started'), !reply?.ok);
  });
  button(actions, t('multi-control-ws.fleet.go_home'), async () => {  // 붙은 로봇마다 자기 출발점으로 (미션 중에는 먼저 정지)
    const reply = await host.rpc('fleet/home', {});
    answer(reply?.ok ? t('multi-control-ws.fleet.all_robots_are_on_the') : reply?.error ? told(reply.error) : t('multi-control-ws.common.not_sent_home'), !reply?.ok);
  });
  button(actions, t('multi-control-ws.fleet.stop'), async () => {
    await host.rpc('fleet/stop', {});
    answer(t('multi-control-ws.fleet.stopped_the_orders_left_are'));
  });

  function cell(row, text, className = '') {
    const td = element('td', className, text);
    row.append(td);
    return td;
  }
  function header(table, names) {
    table.replaceChildren();
    const tr = element('tr');
    for (const name of names) tr.append(element('th', '', name));
    table.append(tr);
  }

  function showRobots(robots) {
    header(robotsTable, [t('multi-control-ws.fleet.robot'), t('multi-control-ws.fleet.state'), t('multi-control-ws.fleet.vertex_next'), t('multi-control-ws.fleet.order'), t('multi-control-ws.fleet.traffic'), '']);
    for (const robot of robots || []) {
      const traffic = robot.traffic || {};
      const tr = element('tr', robot.lost ? 'lost' : '');  // 붙어 있다가 끊긴 로봇: 붉은 테두리
      cell(tr, `${robot.key} ${robot.name}`);
      say(cell(tr, robot.cleared ? t('multi-control-ws.fleet.disconnected_taken_away') : robot.lost ? t('multi-control-ws.dispatcher.the_robot_disconnected') : STATE[robot.state] || robot.state, robot.state === 'ready' ? 'ok' : robot.state === 'error' || robot.lost ? 'bad' : 'wait'), told(robot.detail || ''), 'title');
      cell(tr, traffic.at ? `${traffic.at}${traffic.heading ? ` → ${traffic.heading}` : ''}` : '-');
      cell(tr, traffic.order ? `${traffic.order} → ${traffic.goal}` : '-');
      cell(tr, traffic.waiting ? told(traffic.waiting) : traffic.mutexes?.length ? t('multi-control-ws.fleet.shared', traffic.mutexes.join(' ')) : '', traffic.waiting ? 'wait' : 'muted');
      const last = cell(tr, '');
      // 치움 (자리 풀기): 끊긴 로봇을 사람이 경기장에서 치웠을 때만 — 그 자리에 아직 있으면 다른 로봇이 지나가다 부딪힌다
      if (robot.lost && !robot.cleared) {
        button(last, t('multi-control-ws.fleet.taken_away_free_its_place'), async () => {
          if (!window.confirm(now('multi-control-ws.fleet.is_it_out_of_the_arena', robot.name, robot.home))) return;
          const reply = await host.rpc('fleet/clear', { robot: robot.name });
          answer(reply?.ok ? t('multi-control-ws.fleet.its_place_is_free', robot.name) : told(reply?.error || ''), !reply?.ok);
        });
      }
      robotsTable.append(tr);
    }
  }

  function showPlan(plan, run) {
    if (!plan) {
      planTitle.textContent = '';
      planTable.replaceChildren();
      return;
    }
    say(planTitle, t('multi-control-ws.fleet.plan_handover_s_j17_last', plan.policy, plan.handoff, plan.owner, Number(plan.predicted_last).toFixed(1)));
    header(planTable, [t('multi-control-ws.fleet.order'), t('multi-control-ws.fleet.robot'), t('multi-control-ws.fleet.destination'), t('multi-control-ws.fleet.sent_plan_real'), t('multi-control-ws.fleet.arrived_expected_real')]);
    for (const job of plan.jobs || []) {
      const tr = element('tr');
      cell(tr, job.order);
      const handed = run?.handed?.[job.order];
      const pending = run?.pending?.[job.order];
      if (pending !== undefined) say(cell(tr, t((tr) => `${job.robot} (${tr('multi-control-ws.fleet.disconnected_looking_for_another')})`), 'bad'), told(pending), 'title');
      else if (handed) say(cell(tr, `${handed.to} ← ${handed.from}`, 'wait'), t('multi-control-ws.fleet.took_it_over_from_at', handed.to, handed.from, Number(handed.at).toFixed(1)), 'title');
      else cell(tr, job.robot);
      cell(tr, job.goal);
      const sent = run?.sent?.[job.order];
      const arrived = run?.arrived?.[job.order];
      cell(tr, `+${job.release} · ${sent !== undefined ? `+${Number(sent).toFixed(1)}` : '-'}`);
      cell(tr, `+${Number(job.predicted).toFixed(1)} · ${arrived !== undefined ? `+${Number(arrived).toFixed(1)}` : '-'}`, arrived !== undefined ? 'ok' : '');
      planTable.append(tr);
    }
    const notes = [];
    for (const [order, why] of Object.entries(run?.pending || {})) notes.push((tr) => `${order}: ${tr('multi-control-ws.fleet.disconnected_looking_for_another')}${why ? ` — ${tr(told(why))}` : ''}`);
    for (const [order, h] of Object.entries(run?.handed || {})) notes.push((tr) => `${order}: ${tr('multi-control-ws.fleet.took_it_over_from_at', h.to, h.from, Number(h.at).toFixed(1))}`);
    say(handNotes, t((tr) => notes.map((note) => note(tr)).join(' · ')));
    handNotes.className = Object.keys(run?.pending || {}).length ? 'bad' : 'muted';
  }

  async function refresh() {
    try {
      const status = await host.rpc('fleet/status', {});
      if (status?.error) {
        answer(told(status.error), true);
        return;
      }
      showRobots(status.robots);
      const run = status.run;
      if (run) {
        showPlan(run.plan, run);
        const times = Object.values(run.arrived || {});
        say(runLine, run.finished
          ? (times.length === (run.plan.jobs || []).length
            ? t('multi-control-ws.fleet.done_last_arrival_s_spread', Math.max(...times).toFixed(1), (Math.max(...times) - Math.min(...times)).toFixed(1), run.folder)
            : t('multi-control-ws.fleet.stopped'))
          : t('multi-control-ws.fleet.running_s_arrived', Number(run.elapsed).toFixed(1), times.length, (run.plan.jobs || []).length));
      }
    } catch {
      // viz 가 다시 붙는 중
    }
  }
  refresh();
  setInterval(refresh, 500);
}
