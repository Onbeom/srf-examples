import { element, button } from './util.js';
import { alias, setAlias, label } from './robot_names.js';

// Robots 탭 (멀티 로봇): 붙은 로봇 목록 · 표시 이름 · 로봇별 2D / 3D 뷰 등록 (레고처럼 — 처음엔 아무 뷰도 없다) · 상단 로봇 배지.
//   로봇 뷰를 열면 코어가 그 로봇을 "보는 로봇" 으로 삼는다: 화면 · 지도 · 경로 · 보내는 명령 (Initialpose · 목표 · 지도 불러오기) 이 그 로봇 것만.
//   등록한 뷰와 표시 이름은 이 브라우저에 저장한다.
const SELF = 'viz';  // 이 viz 자신의 App 이름 (viz/web/main.cpp)
const LIVE_MS = 5000;
const VIEWS_KEY = 'srf.robotViews';
const ALL = '*';  // 모든 로봇을 같이 그리는 뷰

const STYLE = `
.mr-view { position: absolute; inset: 0; padding: 48px 12px 12px; overflow: auto; color: var(--text); }
.mr-bar { display: flex; align-items: center; gap: 10px; margin-bottom: 10px; }
.mr-bar .muted { font-size: 12px; }
.mr-card { display: grid; grid-template-columns: 16px minmax(120px, 1fr) auto; align-items: center; gap: 6px 10px; padding: 10px 12px; margin-bottom: 8px;
  border: 1px solid var(--line); border-radius: 6px; background: var(--panel); }
.mr-card.gone { opacity: 0.5; }
.mr-card.focus { border-color: var(--accent); }
.mr-card .name { font-weight: 600; font-size: 14px; }
.mr-card .meta { grid-column: 2 / 4; color: var(--muted); font-size: 12px; }
.mr-card .actions { display: flex; gap: 6px; flex-wrap: wrap; justify-content: flex-end; }
.mr-card input { font: inherit; padding: 2px 6px; width: 160px; }
.mr-hint { color: var(--muted); font-size: 12px; margin-top: 8px; line-height: 1.5; }
.view-tab .mr-close { margin-left: 6px; opacity: 0.6; padding: 0 3px; }
.view-tab .mr-close:hover { opacity: 1; color: var(--danger, #e66); }
`;

export function init(host) {
  const view = host.addView({ id: 'robots', title: 'Robots', robots: 'none' });
  const style = document.createElement('style');
  style.textContent = STYLE;
  document.head.append(style);

  const root = element('div', 'mr-view');
  const bar = element('div', 'mr-bar');
  const found = element('span', 'muted');
  const list = element('div');
  const discovered = element('div');  // 로봇 찾기 결과: 같은 네트워크에 있는데 이 viz 에 안 붙은 것
  const hint = element('div', 'mr-hint',
    '로봇은 이 PC 의 :9100 으로 붙어 온다 (로봇의 run.sh — SRF_VIZ_SERVER). 안 보이면 로봇 엔진 · 와이파이 · PC 방화벽을 본다. ' +
    '로봇 뷰를 열면 그 로봇을 본다: 지도 불러오기 (SLAM 패널) · Initialpose · 목표 (Navigation 패널) 는 보는 로봇에게만 간다.');
  root.append(bar, list, discovered, hint);
  view.panel.append(root);

  const robots = new Map();  // 꼬리표 "이름(id)" → { name, id, at, rtt } — 이름이 같아도 id 가 다르면 다른 로봇
  host.setRobotLabeler((name) => alias(name));  // 코어 (2D · 3D 이름표 · 왼쪽 Robots · 진단) 도 별칭으로
  host.onTopic('srf/apps', (message, origin) => {
    let info;
    try { info = JSON.parse(message.data); } catch { return; }
    if (!info?.app || info.app === SELF || !origin) return;  // 이 viz 자신은 로봇이 아니다
    const link = (info.links || []).find((item) => item.dir === 'out');
    robots.set(origin, { name: info.app, id: String(info.id), at: Date.now(), rtt: link?.rtt_ms });
  }, { allOrigins: true });
  const robotName = (origin) => robots.get(origin)?.name ?? origin.replace(/\([0-9a-f]+\)$/, '');
  const robotLabel = (origin) => host.robotLabel(origin) || label(robotName(origin));

  // ---- 로봇 뷰 (등록 · 닫기 · 저장) ----
  const views = new Map();  // view id → { robot, mode, tab }
  // 저장은 로봇 이름으로 (id 는 로봇을 다시 켜면 바뀐다) — 그 이름의 로봇이 붙으면 다시 연다
  const savedViews = () => { try { return JSON.parse(localStorage.getItem(VIEWS_KEY) || '[]'); } catch { return []; } };
  const persist = () => {
    const keep = savedViews().filter((saved) => ![...robots.values()].some((robot) => robot.name === saved.robot));  // 지금 없는 로봇의 저장은 둔다
    const now = [...views.values()].map(({ robot, mode }) => ({ robot: robot === ALL ? ALL : robotName(robot), mode }));
    try { localStorage.setItem(VIEWS_KEY, JSON.stringify([...keep, ...now])); } catch { /* 이번만 */ }
  };
  const restored = new Set();
  function restoreViews(origin, name) {
    if (restored.has(origin)) return;
    restored.add(origin);
    for (const saved of savedViews()) if (saved.robot === name && (saved.mode === 'map' || saved.mode === '3d')) openView(origin, saved.mode, false);
  }
  const viewTitle = (robot, mode) => (robot === ALL ? (mode === '3d' ? '3D 맵' : '2D 맵') : `${robotLabel(robot)} · ${mode === '3d' ? '3D' : '2D'}`);
  function openView(robot, mode, activate = true) {
    const robotView = host.addRobotView({ robot, mode, title: viewTitle(robot, mode) });
    if (!views.has(robotView.id)) {
      const close = element('span', 'mr-close', '×');
      close.title = '이 뷰 닫기';
      close.addEventListener('click', (event) => {
        event.stopPropagation();
        host.removeView(robotView.id);
        views.delete(robotView.id);
        persist();
        render();
      });
      robotView.tab.append(close);
      views.set(robotView.id, { robot, mode, tab: robotView.tab });
      persist();
    }
    if (activate) robotView.activate();
    render();
  }
  window.addEventListener('robot-aliases', () => {
    for (const { robot, mode, tab } of views.values()) tab.firstChild.nodeValue = viewTitle(robot, mode);
    render();
  });

  // ---- 로봇 찾기 · 목록 ----
  let editing = null;  // 표시 이름을 고치는 로봇
  const findButton = button(bar, '로봇 찾기', async () => {
    findButton.disabled = true;
    findButton.textContent = '찾는 중…';
    try {
      const found = await host.rpc('robots/discover', {}, 8000);  // 같은 네트워크의 비콘 (로봇 엔진은 1초마다 알린다)
      const now = Date.now();
      const missing = (found || []).filter((app) => app.name !== SELF && ![...robots.values()].some((robot) => robot.name === app.name && now - robot.at < LIVE_MS));
      discovered.replaceChildren();
      for (const app of missing) {
        const card = element('div', 'mr-card gone');
        card.append(element('span', 'dot off'), element('span', 'name', label(app.name)), element('div', 'actions'),
          element('div', 'meta', `찾음 · ${app.host}:${app.port} — 이 viz 에 안 붙었다 (로봇의 SRF_VIZ_SERVER 가 이 PC:9100 인지 · 토큰${app.auth ? ' 필요' : ''})`));
        discovered.append(card);
      }
      host.toast(`네트워크에서 ${(found || []).filter((app) => app.name !== SELF).length}개 찾음 · 안 붙은 것 ${missing.length}개`);
    } catch (error) {
      host.toast(`로봇 찾기: ${error.message}`);
    } finally {
      findButton.disabled = false;
      findButton.textContent = '로봇 찾기';
    }
  });
  for (const mode of ['map', '3d']) button(bar, `${mode === '3d' ? '3D' : '2D'} 맵 열기 (여러 로봇)`, () => openView(ALL, mode));
  bar.append(found);
  // 여러 로봇 2D 맵 · 3D 맵은 메인 탭으로 늘 연다 (Robots 탭 바로 뒤)
  setTimeout(() => {
    restoreViews(ALL, ALL);
    let after = view.tab;
    for (const mode of ['map', '3d']) {
      openView(ALL, mode, false);
      const tab = [...views.values()].find((item) => item.robot === ALL && item.mode === mode)?.tab;
      if (tab) after.after(tab), after = tab;
    }
  }, 0);

  function render() {
    const now = Date.now();
    const focus = host.focusRobot();
    const entries = [...robots.entries()].sort(([a], [b]) => a.localeCompare(b));
    const live = entries.filter(([, robot]) => now - robot.at < LIVE_MS).length;
    found.textContent = `붙은 로봇 ${live}대${focus ? ` · 보는 로봇: ${robotLabel(focus)}` : ''}`;
    if (editing && document.activeElement?.dataset?.robot === editing) return;  // 이름을 고치는 동안 다시 그리지 않는다
    list.replaceChildren();
    for (const [origin, robot] of entries) {
      const name = origin;  // 아래에서 로봇 열쇠 = 꼬리표
      const isLive = now - robot.at < LIVE_MS;
      const card = element('div', `mr-card${isLive ? '' : ' gone'}${focus === name ? ' focus' : ''}`);
      const dot = element('span', `dot ${isLive ? 'on' : 'off'}`);
      let title;
      if (editing === name) {
        title = document.createElement('input');
        title.value = alias(robot.name);
        title.dataset.robot = name;
        title.placeholder = robot.name;
        const done = (save) => { if (save) setAlias(robot.name, title.value); editing = null; render(); };
        title.addEventListener('keydown', (event) => { if (event.key === 'Enter') done(true); if (event.key === 'Escape') done(false); });
        title.addEventListener('blur', () => done(true));
        setTimeout(() => title.focus(), 0);
      } else {
        title = element('span', 'name', robotLabel(name) === robot.name ? robot.name : `${robotLabel(name)} (${robot.name})`);
      }
      const actions = element('div', 'actions');
      button(actions, '이름 바꾸기', () => { editing = name; render(); });
      const meta = element('div', 'meta', `id ${robot.id.slice(0, 6)} · ${isLive ? `연결됨${Number.isFinite(robot.rtt) ? ` · rtt ${Math.round(robot.rtt)} ms` : ''}` : '끊김'}`);
      card.append(dot, title, actions, meta);
      list.append(card);
    }
    if (!entries.length) list.append(element('div', 'mr-hint', '붙은 로봇이 없다'));
    host.setRobotBadges(entries.map(([origin, robot]) => ({ label: robotLabel(origin) + (focus === origin ? ' (보는 중)' : ''), live: now - robot.at < LIVE_MS })));
  }
  window.addEventListener('robot-focus', render);
  setInterval(render, 1000);
  render();
}
