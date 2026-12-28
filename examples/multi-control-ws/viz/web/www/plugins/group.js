import { say, t } from '../i18n.js';
import { told } from './fleet.js';
import { element, button } from './util.js';

// 무리 (부대) 탭: 번호 1~9 마다 로봇 이름 목록. viz 중앙 서버의 GroupNode (viz/nodes/group) 가 가지고 토픽 "group" 으로 알린다 (화면이 여럿이어도 같다).
//   넣기: RTS 에서 고른 로봇을 번호에 (RTS 의 Shift+숫자와 같다). 고르기: 그 무리를 RTS 에서 고른다 (숫자 키와 같다) → 기준 ★ 이 따라간다.
//   고르기 · 정지는 RTS (rts.js) 가 한다: window 이벤트 rts-select · rts-stop 을 보낸다. 지금 고른 로봇은 rts.js 의 rts-selection 으로 받는다.
//   이름으로 둔다 — 로봇이 다시 켜져 App id 가 바뀌어도 같은 무리. 끊긴 로봇은 붉게 보이고 고르기 · 정지에서 빠진다.
const SELF = 'viz';
const LIVE_MS = 5000;  // srf/apps 소식이 이만큼 없으면 끊긴 로봇 (rts.js 와 같다)

const STYLE = `
.group table { width: 100%; border-collapse: collapse; font-size: 12px; margin: 6px 0; }
.group th, .group td { text-align: left; padding: 2px 4px; border-bottom: 1px solid var(--line); vertical-align: middle; }
.group th { color: var(--muted); font-weight: 500; }
.group .muted { color: var(--muted); font-size: 12px; line-height: 1.5; }
.group .bad { color: var(--danger, #e66); }
.group .controls { display: flex; gap: 6px; align-items: center; flex-wrap: wrap; margin: 4px 0; }
.group select { font: inherit; padding: 2px 4px; }
.group td button { padding: 1px 6px; margin-right: 4px; }
`;

const nameOf = (tag) => tag.split('#')[0];

export function init(host) {
  const style = document.createElement('style');
  style.textContent = STYLE;
  document.head.append(style);

  const body = host.addPanel(t('multi-control-ws.group.group_panel'), { allApps: true });
  const root = element('div', 'group');
  body.append(root);
  root.append(element('div', 'muted', t('multi-control-ws.group.put_the_apps_chosen_in')));

  let selection = [];  // RTS 에서 고른 로봇 이름
  let groups = {};     // 번호 → 이름들 (group/status)
  const heard = new Map();  // 이름 → 마지막 srf/apps 시각
  const live = (name) => Date.now() - (heard.get(name) || 0) < LIVE_MS;

  host.onTopic('srf/apps', (message, origin) => {
    let app;
    try { app = JSON.parse(message.data); } catch { return; }
    if (app?.app && app.app !== SELF && origin) heard.set(nameOf(origin), Date.now());
  }, { allOrigins: true });

  const current = element('div', 'muted');
  const controls = element('div', 'controls');
  const number = element('select');
  for (let id = 1; id <= 9; ++id) {
    const option = element('option', '', t('multi-control-ws.group.group', id));
    option.value = String(id);
    number.append(option);
  }
  controls.append(number);
  const saveButton = button(controls, t('multi-control-ws.group.put_the_chosen_apps_here'), () => save(number.value, selection));
  const message = element('div', 'muted');
  const table = element('table');
  root.append(current, controls, message, table);
  const answer = (words, bad = false) => { say(message, words); message.className = bad ? 'bad' : 'muted'; };

  window.addEventListener('rts-selection', (event) => { selection = event.detail || []; render(); });

  async function save(id, names) {
    const reply = await host.rpc('group/save', { id: Number(id), robots: names }, 5000, '').catch((error) => ({ error: error.message }));
    if (!reply?.ok) { answer(reply?.error ? told(reply.error) : t('multi-control-ws.group.not_saved'), true); return; }
    answer(names.length ? t('multi-control-ws.group.group_is_now', id, names.join(', ')) : t('multi-control-ws.group.group_is_empty_now', id));
    await refresh();
  }

  function render() {
    say(current, selection.length ? t('multi-control-ws.group.chosen_in_rts', selection.join(', ')) : t('multi-control-ws.group.nothing_is_chosen_in_rts'));
    saveButton.disabled = selection.length === 0;
    table.replaceChildren();
    const head = element('tr');
    for (const text of [t('multi-control-ws.group.number'), t('multi-control-ws.fleet.robots'), '']) head.append(element('th', '', text));
    table.append(head);
    const ids = Object.keys(groups).sort((a, b) => Number(a) - Number(b));
    if (!ids.length) {
      const tr = element('tr');
      const td = element('td', 'muted', t('multi-control-ws.group.there_is_no_group'));
      td.colSpan = 3;
      tr.append(td);
      table.append(tr);
    }
    for (const id of ids) {
      const names = groups[id] || [];
      const tr = element('tr');
      tr.append(element('td', '', id));
      const members = element('td');
      names.forEach((name, i) => {
        if (i) members.append(document.createTextNode(', '));
        members.append(live(name) ? element('span', '', name) : element('span', 'bad', t((tr) => `${name} (${tr('multi-control-ws.fleet.not_connected')})`)));
      });
      tr.append(members);
      const actions = element('td');
      button(actions, t('multi-control-ws.group.choose'), () => window.dispatchEvent(new CustomEvent('rts-select', { detail: { names, what: t('multi-control-ws.group.group', id) } })));
      button(actions, t('multi-control-ws.fleet.stop'), () => window.dispatchEvent(new CustomEvent('rts-stop', { detail: { names } })));
      button(actions, t('multi-control-ws.group.empty_it'), () => save(id, []));
      tr.append(actions);
      table.append(tr);
    }
  }

  async function refresh() {
    try {
      const reply = await host.rpc('group/status', {}, 3000, '');
      if (reply && typeof reply === 'object' && !reply.error) groups = reply;
    } catch {
      // viz 가 다시 붙는 중
    }
    render();
  }
  refresh();
  setInterval(refresh, 1000);
}
