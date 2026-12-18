import { element, button, buttonRow } from './util.js';

// 멀티 로봇 Teleop 탭: 붙은 로봇 (srf/apps 로 알려진 App) 을 체크박스로 고르면 키보드 WASD · 방향키와 화면 버튼의 주행 명령이
// 고른 로봇 모두에게만 간다 (여럿이면 동시에). 선택은 저장하지 않는다 — 새로 열면 아무도 안 골라진 상태다 (조용히 움직이지 않게).
// 키보드는 코어가 받는다 (host.setTeleopTargets 로 대상이 정해진다). Q / Z 는 속도.
const SELF = 'multi_control_viz_web';
const LIVE_MS = 5000;

const STYLE = `
.mt-view { position: absolute; inset: 0; padding: 48px 12px 12px; overflow: auto; color: var(--text); display: grid; grid-template-columns: minmax(260px, 1fr) minmax(260px, 1fr); gap: 12px; align-content: start; }
.mt-box { background: var(--panel); border: 1px solid var(--line); border-radius: 6px; padding: 10px 12px; }
.mt-box h3 { margin: 0 0 8px; font-size: 12px; color: var(--muted); font-weight: 600; }
.mt-robot { display: flex; align-items: center; gap: 8px; padding: 8px 10px; margin-bottom: 6px; border: 1px solid var(--line); border-radius: 6px; cursor: pointer; background: var(--bg); }
.mt-robot:hover { border-color: var(--accent); }
.mt-robot.on { border-color: var(--accent); background: rgba(80, 200, 160, 0.12); }
.mt-robot.gone { opacity: 0.45; }
.mt-robot input { width: 18px; height: 18px; flex: none; }
.mt-robot .name { font-weight: 600; font-size: 14px; }
.mt-robot .id { color: var(--muted); font-family: ui-monospace, monospace; font-size: 12px; }
.mt-robot .state { margin-left: auto; color: var(--muted); font-size: 12px; }
.mt-hint { color: var(--muted); font-size: 12px; margin-top: 6px; }
.mt-hint.warn { color: var(--warn); }
.mt-speed { display: grid; grid-template-columns: minmax(0, 1fr) 70px; gap: 4px 8px; margin-bottom: 10px; }
.mt-speed input { width: 100%; }
.mt-pad { display: grid; grid-template-columns: repeat(3, 72px); gap: 6px; justify-content: start; }
.mt-pad button { height: 56px; font-size: 20px; }
`;

export function init(host) {
  const view = host.addView({ id: 'teleop', title: 'Teleop' });
  const style = document.createElement('style');
  style.textContent = STYLE;
  document.head.append(style);

  const root = element('div', 'mt-view');
  const robotsBox = element('div', 'mt-box');
  robotsBox.append(element('h3', '', '로봇 (붙어 있는 것) — 눌러서 고른다. 여러 대를 같이 고르면 동시에 움직인다'));
  const list = element('div');
  const hint = element('div', 'mt-hint');
  robotsBox.append(list, hint);
  const driveBox = element('div', 'mt-box');
  driveBox.append(element('h3', '', '주행 — 키보드 W A S D · 방향키 (Q 빠르게 · Z 느리게) 또는 아래 버튼'));
  root.append(robotsBox, driveBox);
  view.panel.append(root);

  const robots = new Map();   // App 이름 → { id, at }
  const selected = new Set();

  host.onTopic('srf/apps', (message) => {
    let info;
    try { info = JSON.parse(message.data); } catch { return; }
    if (!info || !info.app || info.app === SELF) return;  // 이 viz 자신은 로봇이 아니다
    robots.set(info.app, { id: String(info.id), at: Date.now() });
  });

  function applyTargets() {
    host.setTeleopTargets([...selected]);
    render();
  }

  function render() {
    const now = Date.now();
    list.replaceChildren();
    for (const [name, robot] of [...robots.entries()].sort(([a], [b]) => a.localeCompare(b))) {
      const live = now - robot.at < LIVE_MS;
      const rowNode = element('label', `mt-robot${selected.has(name) ? ' on' : ''}${live ? '' : ' gone'}`);
      const box = document.createElement('input');
      box.type = 'checkbox';
      box.checked = selected.has(name);
      box.addEventListener('change', () => {
        if (box.checked) selected.add(name); else selected.delete(name);
        applyTargets();
      });
      rowNode.append(box, element('span', 'name', name), element('span', 'id', `(${robot.id.slice(0, 6)})`),
        element('span', 'state', live ? '연결됨' : '끊김'));
      list.append(rowNode);
    }
    if (!robots.size) list.append(element('div', 'mt-hint', '붙은 로봇이 없다 (로봇의 SRF_VIZ_SERVER 가 이 PC:9100 인지 본다)'));
    hint.className = selected.size ? 'mt-hint' : 'mt-hint warn';
    hint.textContent = selected.size
      ? `선택 ${selected.size}대: ${[...selected].join(', ')} — 명령은 이 로봇들에게만 간다`
      : '로봇을 고르지 않았다 — 키를 눌러도 아무 명령도 나가지 않는다';
  }

  // 속도: 키보드 Q/Z 와 같은 값을 쓴다
  const speedBox = element('div', 'mt-speed');
  const linearInput = Object.assign(document.createElement('input'), { type: 'range', min: '0.05', max: '0.30', step: '0.01', value: '0.18' });
  const angularInput = Object.assign(document.createElement('input'), { type: 'range', min: '0.3', max: '1.8', step: '0.05', value: '0.8' });
  const linearValue = element('span', 'muted');
  const angularValue = element('span', 'muted');
  speedBox.append(linearInput, linearValue, angularInput, angularValue);
  const showSpeed = (linear, angular) => {
    linearValue.textContent = `${Number(linear).toFixed(2)} m/s`;
    angularValue.textContent = `${Number(angular).toFixed(2)} rad/s`;
  };
  const syncSpeed = () => { showSpeed(linearInput.value, angularInput.value); host.setTeleopSpeed(Number(linearInput.value), Number(angularInput.value)); };
  host.onTeleopSpeed?.((linear, angular) => { linearInput.value = String(linear); angularInput.value = String(angular); showSpeed(linear, angular); });
  linearInput.addEventListener('input', syncSpeed);
  angularInput.addEventListener('input', syncSpeed);
  syncSpeed();
  driveBox.append(speedBox);

  // 방향 버튼: 누르고 있는 동안 50 ms 마다 보낸다 (core 의 teleop 과 같다)
  let timer = null;
  const send = (linear, angular) => host.sendTwist('cmd_vel_teleop', linear, angular);
  const start = (linear, angular) => { if (timer) clearInterval(timer); send(linear, angular); timer = setInterval(() => send(linear, angular), 50); };
  const release = () => { if (!timer) return; clearInterval(timer); timer = null; send(0, 0); };
  const pad = element('div', 'mt-pad');
  const cell = (label, linear, angular, cls = '') => {
    const node = element('button', cls, label);
    node.type = 'button';
    node.addEventListener('pointerdown', (event) => { event.preventDefault(); node.setPointerCapture(event.pointerId); start(linear(), angular()); });
    node.addEventListener('pointerup', release);
    node.addEventListener('pointercancel', release);
    return node;
  };
  const lin = () => Number(linearInput.value);
  const ang = () => Number(angularInput.value);
  const blank = () => element('span');
  pad.append(blank(), cell('↑', lin, () => 0), blank(),
    cell('←', () => 0, ang), cell('STOP', () => 0, () => 0, 'danger'), cell('→', () => 0, () => -ang()),
    blank(), cell('↓', () => -lin() * 0.65, () => 0), blank());
  driveBox.append(pad);
  const stopRow = buttonRow(driveBox);
  stopRow.style.marginTop = '10px';
  // 전체 정지: 고른 것과 상관없이 붙은 모든 로봇을 세운다
  button(stopRow, '전체 정지 (붙은 모든 로봇)', () => {
    const keep = host.getTeleopTargets();
    host.setTeleopTargets(null);
    host.sendTwist('cmd_vel_teleop', 0, 0);
    host.setTeleopTargets(keep ?? []);
  }, 'danger');
  window.addEventListener('pointerup', release, true);
  window.addEventListener('blur', release);
  document.addEventListener('visibilitychange', () => { if (document.hidden) release(); });

  host.setTeleopTargets([]);  // 아무도 안 골랐다 — 고를 때까지 키보드도 아무 명령을 안 낸다
  setInterval(render, 1000);
  render();
}
