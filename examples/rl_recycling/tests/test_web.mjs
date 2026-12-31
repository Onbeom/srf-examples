// The web panels and the tab of this app (artifacts/viz/web/rl_recycling.js) in a real Chrome, only the host is played: what goes to the robot for each press, and what does not: for a goal that was given up, for a switch the robot told nothing about, what belongs to the robot before when another one is chosen, when the tabs are left.
//   node tests/test_web.mjs [rl_recycling.js]
import assert from 'node:assert/strict';
import { fileURLToPath } from 'node:url';
import { playPage } from '../../../libs/srf-viz/tests/web/play_page.mjs';

const js = process.argv[2] ?? fileURLToPath(new URL('../artifacts/viz/web/rl_recycling.js', import.meta.url));

// runs in the browser. sent = what would move the robot or stop it
const PAGE = async () => {
  const sent = [], topics = {}, references = [], ends = [];  // ends: of the goals, by their order
  let answerMs = 0;  // a goal is answered after
  let chosen = '', reference = 'ant', late = 0, plan;  // the targets in the address · the robot that is looked at · a path takes (ms) · the last plan of Nav2
  const policies = { ant: ['plain', 'second'], bee: ['other', 'second'] }, slow = { ant: 0, bee: 0 };  // of each robot, the default first · its answer takes (ms)
  const answers = { 'recycle/start': { accepted: true }, 'recycle/stop': { success: true }, 'nav_cell/plan': { ok: true, cells: [], gates: [], waypoints: [] }, 'nav_cell/preview': { ok: true, cells: [], gates: [], waypoints: [] }, 'nav_cell/goto': { ok: true, accepted: true, cells: [], gates: [], waypoints: [] } };
  const host = {
    window, app: { observeMessage: () => ({ subscribe() {} }) }, registerTopic: async () => {}, subscribe: (name, heard) => { (topics[name] ??= []).push(heard); }, latest: (name) => (name === 'plan' ? plan : undefined), robotPose: () => null, toast() {},
    references: { subscribe: (heard) => { references.push(heard); } }, router: { getSearchParams: () => new URLSearchParams(chosen), replaceUpsertSearchParam() {} }, targets: () => ['ant', 'detector'], reference: () => reference, setReference: (origin) => sent.push('reference ' + origin), setTarget: (origin, on) => sent.push(`target ${origin} ${on}`), getParameters: async () => ({}),
    setParameters: async (node, values) => { sent.push([node, JSON.stringify(values)].join(' ')); return { results: [{ successful: true }] }; },
    callService: async (method, params = {}) => {
      if (method === 'recycle/policies') {
        const [robot] = reference.split('#'), names = policies[robot];
        await wait(slow[robot]);
        return { policies: names.map((name) => ({ name })), default: names[0] };
      }
      sent.push([method, ...Object.entries(params).filter(([key]) => ['x', 'skill', 'text', 'marker'].includes(key)).map(([key, value]) => key + '=' + (typeof value === 'number' ? Math.round(value * 100) / 100 : value))].join(' '));
      if (['nav_cell/plan', 'nav_cell/preview'].includes(method)) await wait(late);
      return answers[method] ?? { ok: true };
    },
    sendGoal: async (action, goal) => ({ ...(await wait(answerMs), await host.callService(action, goal)), result: new Promise((done, fail) => { ends.push({ done, fail }); }) }), cancelGoal: (action, params) => host.callService(action, params),
  };
  const say = (name, message, origin) => { for (const heard of topics[name] ?? []) heard(message, origin); }, text = (name, data) => say(name, { data: typeof data === 'string' ? data : JSON.stringify(data) });
  const diagnose = (enable) => say('diagnostics', { status: ['rl_controller_server: FollowPath', 'rl_pick: pick'].map((name) => ({ level: 0, name, message: '', values: [{ key: 'enable', value: enable }] })) });
  const look = (origin) => { reference = origin; for (const heard of references) heard(origin); };
  Element.prototype.setPointerCapture = () => {};
  const plugins = (await import('/panel.js')).default, shown = {};
  for (const [name, make] of Object.entries(plugins)) shown[name] = make(host);
  const show = async (screen, css = '') => {
    const room = document.createElement('div');
    room.style.cssText = css;
    document.body.append(room);
    room.append(screen.factory);
    screen.connected?.(host, screen.factory);
    await wait(150);
    return screen.factory;
  };
  const got = {}, step = async (name, act, ms = 300) => {
    sent.length = 0;
    await act();
    await wait(ms);
    got[name] = [...sent];
  };
  const pointer = (canvas) => (type, x, y) => canvas.dispatchEvent(new PointerEvent(type, { bubbles: true, cancelable: true, pointerId: 1, button: 0, clientX: x, clientY: y }));

  await step('nobody chose an App: the one with the mission', () => say('recycle/status', { data: '{"state":"idle"}' }, 'ant'));
  await step('the status of a second robot with a mission', () => say('recycle/status', { data: '{"state":"idle"}' }, 'bee'));
  chosen = 'targets=detector';
  await step('an App was chosen', () => say('recycle/status', { data: '{"state":"idle"}' }, 'ant'));

  const mission = shown.mission, status = { now: 1, skills: [{ name: 'goto', title: 'goto', state: '사용중', since: 0 }, { name: 'home', title: 'home', state: '대기', since: 0 }] };
  text('skills/status', status);
  say('map_markers', { zones: [], markers: [{ name: 'dock', kind: 'dock', pose: { position: { x: 1, y: 1, z: 0 }, orientation: { x: 0, y: 0, z: 0, w: 1 } }, properties: {} }] });
  const skills = await show(mission.menu), press = (text) => [...skills.querySelectorAll('.run button')].find((one) => one.textContent === text).click();
  await step('go nowhere', () => press('goto'));
  await step('go to a marker, the map was never open', () => { skills.querySelector('.goto').value = 'dock'; press('goto'); });
  await step('a skill', () => press('home'));
  await step('how a goal ended', async () => {
    const line = () => skills.innerText.match(/^home: .*/m)?.[0] ?? 'nothing', say = async (end) => { press('home'); await wait(50); sent.length = 0; end(ends.at(-1)); await wait(50); told.push(line()); }, told = [];
    await say(({ done }) => done({ ok: true, state: 'done' }));
    await say(({ fail }) => fail(new Error('the arm is stuck')));
    await say(({ done }) => done({ ok: false, state: 'stopped' }));
    await say(({ fail }) => fail(Object.assign(new Error('websocket closed'), { name: 'Disconnected' })));
    await say(({ done }) => { look('bee'); done({ state: 'done' }); });
    look('ant');
    answerMs = 100;
    press('home');
    look('bee');  // before the answer
    await wait(200);
    ends.at(-1).done({ state: 'done' });
    await wait(50);
    told.push(line());
    look('ant');
    answerMs = 0;
    press('home');
    await wait(50);
    const before = ends.at(-1);
    press('home');
    await wait(50);
    before.done({ state: 'stopped' });
    await wait(50);
    told.push(line());
    const running = ends.at(-1);
    answers['recycle/start'] = { accepted: false };
    press('home');
    await wait(50);
    answers['recycle/start'] = { accepted: true };
    running.done({ state: 'stopped' });
    await wait(50);
    told.push(line());
    sent.length = 0;
    sent.push(...told);
  });
  await step('stop a skill', () => skills.querySelector('.skill .danger').click());
  await step('stop all', () => skills.querySelector('.stop-all').click());
  const map = await show(mission.main, 'position: absolute; left: 0; top: 0; width: 1200px; height: 600px'), on = pointer(map.querySelector('canvas')), tap = (x, y) => { on('pointerdown', x, y); on('pointerup', x, y); };
  await step('drive without a goal', () => map.querySelector('.drive-cells').click());
  await step('a goal is only planned', () => { map.querySelector('.set-goal').click(); tap(200, 200); tap(250, 200); });
  await step('a press after that', () => tap(300, 300));
  await step('drive', () => map.querySelector('.drive-cells').click());
  await step('stop', () => map.querySelector('.stop').click());
  await step('a goal that was given up', () => { map.querySelector('.set-goal').click(); tap(200, 200); map.querySelector('.cancel').click(); tap(250, 200); });

  const searched = (x) => say('map_markers', { zones: [], markers: [{ name: 'search_1', kind: 'search', pose: { position: { x, y: 1, z: 0 }, orientation: { x: 0, y: 0, z: 0, w: 1 } }, properties: {} }] });
  await step('a goal and a search point', () => { searched(1); map.querySelector('.set-goal').click(); tap(200, 200); tap(250, 200); }, 600);
  await step('another robot is chosen while a goal is set and a route is due', () => {
    searched(2);
    map.querySelector('.set-goal').click();
    tap(300, 200);
    look('bee');
    tap(350, 200);
    map.querySelector('.drive-cells').click();
    map.querySelector('.drive-route').click();
    for (const goal of ['', 'search_1']) { skills.querySelector('.goto').value = goal; press('goto'); }
  }, 600);
  look('ant');
  await step('the same place on the first robot again', () => searched(2), 600);
  await step('a place was typed for the robot before', () => { skills.querySelector('.goto').value = '1, 2'; look('bee'); press('goto'); });
  look('ant');
  await step('the paths of the robot before come late, the new one has a plan', async () => {
    late = 400;
    map.querySelector('.set-goal').click();
    tap(200, 200);
    tap(250, 200);
    searched(3);
    await wait(500);  // the preview was asked
    map.querySelector('.preview-goal').click();
    for (const x of [200, 250, 300, 350]) tap(x, 200);
    map.querySelector('.set-goal').click();
    tap(200, 200);
    tap(250, 200);
    look('bee');
    plan = { poses: [] };
    say('plan', plan);
    await wait(700);
    const { cellPlan, searchPreview, goalPreview, plan: shownPlan } = map.routes;
    sent.push(...Object.entries({ cellPlan, searchPreview, goalPreview }).filter(([, path]) => path).map(([name]) => name + ' of the robot before'), shownPlan ? 'the plan is shown' : 'the plan is hidden');
    late = 0;
  });
  look('ant');

  const recycle = await show(shown.recycle.menu);
  await step('recycle', () => recycle.querySelector('.go').click());
  await step('back home', () => recycle.querySelector('.back').click());
  await step('stop recycling', () => recycle.querySelector('.stop').click());
  await step('another robot, its policies are not known yet', () => { slow.bee = 200; look('bee'); recycle.querySelector('.go').click(); });
  await step('its policies', () => recycle.querySelector('.go').click());
  await step('the answer of the robot before comes late', async () => { look('ant'); look('bee'); look('ant'); await wait(300); recycle.querySelector('.go').click(); });

  await step('the same robot was started again: the chosen policy stays', async () => { recycle.querySelector('.policy').value = 'second'; look('ant#2'); await wait(100); recycle.querySelector('.go').click(); });
  await step('and after its default was chosen, the default', async () => { recycle.querySelector('.policy').value = 'plain'; look('ant#3'); await wait(100); recycle.querySelector('.go').click(); });
  await step('another robot that has the chosen name: its default', async () => { recycle.querySelector('.policy').value = 'second'; look('bee'); await wait(300); recycle.querySelector('.go').click(); });

  const [policy] = shown.rl.menu, panel = await show(policy), nav = panel.querySelector('.nav'), pick = panel.querySelector('.pick');
  await step('a switch the robot told nothing about', () => { nav.click(); pick.click(); });
  await step('the policies are switched off', () => { diagnose('true'); nav.click(); pick.click(); });
  await step('pressed again before the robot answers', () => nav.click());
  await step('the robot says off', () => { diagnose('false'); nav.click(); });
  await step('another robot is chosen', () => { look('bee'); nav.click(); pick.click(); });
  await step('all the tabs are left', () => { diagnose('true'); for (const { main, menu } of Object.values(shown)) for (const screen of [main, menu].flat()) screen?.disconnected?.(host, screen.factory); }, 600);
  return got;
};
const page = await playPage({ '/panel.js': js });
const got = await page.evaluate('(' + PAGE + ')()');
await page.close();
assert.deepEqual(got, {
  'nobody chose an App: the one with the mission': ['reference ant', 'target detector false'],
  'the status of a second robot with a mission': [],
  'an App was chosen': [],
  'go nowhere': [],
  'go to a marker, the map was never open': ['recycle/start skill=goto marker=dock'],
  'a skill': ['recycle/start skill=home'],
  'how a goal ended': ['home: rl_recycling.common.done', 'home: rl_recycling.mission.failed', 'home: rl_recycling.common.stopped', 'nothing', 'nothing', 'nothing', 'nothing', 'home: rl_recycling.common.stopped'],  // a lost connection, another robot (also one chosen before the answer) and a stop by the next goal say nothing, a refused goal is no next one
  'stop a skill': ['skills/stop skill=goto'],
  'stop all': ['recycle/stop'],
  'drive without a goal': [],
  'a goal is only planned': ['nav_cell/plan x=-2.24'],
  'a press after that': [],
  drive: ['nav_cell/goto x=-2.24'],
  stop: ['nav/cancel', 'nav_cell/cancel'],
  'a goal that was given up': [],
  'a goal and a search point': ['nav_cell/plan x=-2.24', 'nav_cell/preview'],
  'another robot is chosen while a goal is set and a route is due': [],
  'the same place on the first robot again': ['nav_cell/preview'],
  'a place was typed for the robot before': [],
  'the paths of the robot before come late, the new one has a plan': ['nav_cell/plan x=-2.24', 'nav_cell/preview', 'nav_cell/preview', 'nav_cell/plan x=-2.24', 'the plan is shown'],
  recycle: ['recycle/start text=분리수거해 policy=plain'],
  'back home': ['recycle/start text=중지하고 처음위치로 policy=plain'],
  'stop recycling': ['recycle/stop'],
  'another robot, its policies are not known yet': ['recycle/start text=분리수거해'],
  'its policies': ['recycle/start text=분리수거해 policy=other'],
  'the answer of the robot before comes late': ['recycle/start text=분리수거해 policy=plain'],
  'the same robot was started again: the chosen policy stays': ['recycle/start text=분리수거해 policy=second'],
  'and after its default was chosen, the default': ['recycle/start text=분리수거해 policy=plain'],
  'another robot that has the chosen name: its default': ['recycle/start text=분리수거해 policy=other'],
  'a switch the robot told nothing about': [],
  'the policies are switched off': ['rl_controller_server {"FollowPath.enable":false}', 'rl_pick {"enable":false}'],
  'pressed again before the robot answers': ['rl_controller_server {"FollowPath.enable":false}'],
  'the robot says off': ['rl_controller_server {"FollowPath.enable":true}'],
  'another robot is chosen': [],
  'all the tabs are left': [],
});
console.log('ok');
