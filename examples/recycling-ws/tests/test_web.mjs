// The web panels and tabs of this app (artifacts/viz/web/recycling_ws.js) in a real Chrome, only the host is played: what goes to the robot for each press, and what does not: after a stop, for a goal that was given up, when the tabs are left.
//   node tests/test_web.mjs [recycling_ws.js]
import assert from 'node:assert/strict';
import { readFile } from 'node:fs/promises';
import { createServer } from 'node:http';
import { fileURLToPath } from 'node:url';
import { hasChrome, open, sleep } from '../../../libs/srf-viz/tests/web/browser.mjs';

const viz = fileURLToPath(new URL('../../../libs/srf-viz/artifacts/web', import.meta.url));
const js = process.argv[2] ?? fileURLToPath(new URL('../artifacts/viz/web/recycling_ws.js', import.meta.url));
if (!hasChrome()) { console.log('no Chrome: skipped'); process.exit(0); }

// runs in the browser. sent = what would move the robot or stop it, joints of a move only by their count
const PAGE = async () => {
  const sent = [], topics = {}, wait = (ms) => new Promise((ok) => setTimeout(ok, ms)), words = (what) => (typeof what === 'function' ? what(words) : String(what)), app = document.createElement('div');  // no texts here: the keys are seen
  app.id = 'app';
  app.simpleApplication = { sim: () => ({ t: words, tr: words, say: (node, text, shown = 'textContent') => { node[shown] = words(text); return node; } }) };
  document.body.append(app);
  const note = (name) => (...what) => { sent.push([name, ...what].join(' ')); }, answers = { 'moveit/send_goal': { accepted: true, goal_id: 'g1' }, 'recycle/start': { accepted: true }, 'recycle/stop': { success: true }, 'nav_cell/plan': { ok: true, cells: [], gates: [], waypoints: [] }, 'nav_cell/goto': { ok: true, accepted: true, cells: [], gates: [], waypoints: [] } };
  const tip = [{ name: 'end_effector_link', point: [0.2, 0, 0.15] }];
  let robot = 'one';
  const chosen = [], choose = (name) => { robot = name; for (const heard of chosen) heard(name); };
  const host = {
    window, settings: {}, reference: () => robot, references: { subscribe: (heard) => { chosen.push(heard); } }, app: { observeMessage: () => ({ subscribe() {} }) }, registerTopic: async () => {}, onEvent() {}, onTopic: (name, heard) => { (topics[name] ??= []).push(heard); }, latest: () => undefined, robotPose: () => null, toast() {},
    urdfArmOrigin: () => ({ x: 0, y: 0, z: 0.1 }), urdfLinkFrames: () => tip, urdfWorkspace: () => [], urdfPrimitives: () => [], urdfMeshItems: () => [], armPoints: () => [], isArmLink: () => false, urdfJointAxes: () => [],
    setArmTorque: note('torque'), resetArm: note('reset'), stopArm: note('stopArm'), beep() {},
    sendJointState: (topic) => { if (!sent.includes(topic)) sent.push(topic); },
    rpc: async (method, params = {}) => {
      if (method !== 'recycle/policies') sent.push([method, ...Object.entries(params).filter(([key]) => ['plan_only', 'preset', 'x', 'skill', 'text', 'marker', 'mask'].includes(key)).map(([key, value]) => key + '=' + (typeof value === 'number' ? Math.round(value * 100) / 100 : value))].join(' '));
      return answers[method] ?? { ok: true };
    },
  };
  const say = (name, message) => { for (const heard of topics[name] ?? []) heard(message); }, text = (name, data) => say(name, { data: typeof data === 'string' ? data : JSON.stringify(data) });
  const arm = (first) => say('joint_states', { names: ['joint1', 'joint2', 'joint3', 'joint4', 'gripper_left_joint'], positions: [first, 0, 0, 0, 0.01] });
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

  await step('nothing is open', () => { arm(0); text('moveit_state', 'tcp=0.2,0,0.15;pitch=5;grip=8'); });
  const view = await show(shown.moveit.main, 'position: absolute; left: 0; top: 0'), at = pointer(view.querySelector('canvas')), { target } = view, eye = view.querySelector('canvas').getBoundingClientRect();
  const hit = () => { for (let y = eye.top; y < eye.bottom; y += 8) for (let x = eye.left; x < eye.right; x += 8) { at('pointerdown', x, y); if (target.dragging) return [x, y]; at('pointerup', x, y); } throw new Error('the target is not on the map'); };
  await step('the target is dragged, the panel was never open', async () => { const [x, y] = hit(); at('pointermove', x + 20, y); await wait(250); at('pointerup', x + 20, y); });
  const moveit = await show(shown.moveit.menu);
  await step('Execute after the drag', () => moveit.querySelector('.execute').click());
  await step('a preview is due', () => { const grip = moveit.querySelector('.grip'); for (const value of [3, 4, 5]) { grip.value = value; grip.dispatchEvent(new Event('input', { bubbles: true })); } });
  await step('stow', () => moveit.querySelector('[data-pose=stow]').click());
  await step('cancel', () => moveit.querySelector('.cancel').click());

  const hand = await show(shown.manipulator.menu), slide = (index, value) => { const range = hand.querySelector('.joint[data-index="' + index + '"] > input'); range.value = value; range.dispatchEvent(new Event('input', { bubbles: true })); };
  await step('a slider', () => slide(0, 10), 900);
  await step('it is there', () => {});
  await step('stop on the way', async () => { slide(0, 170); await wait(150); hand.querySelector('.stop-arm').click(); await wait(20); sent.splice(0, sent.length - 1); });
  await step('after the stop', () => {});
  await step('torque off on the way', async () => { arm(0); slide(0, 170); await wait(150); hand.querySelector('.torque-all').click(); sent.splice(0, sent.length - 1); });
  await step('a slider switches its joint on', async () => { slide(1, 1); }, 500);
  await step('servo until the arm is there', async () => { hand.querySelector('.servo').click(); arm(0); slide(0, 20); await wait(150); say('joint_states', { names: ['joint1', 'joint2'], positions: [20 * Math.PI / 180, 1 * Math.PI / 180] }); await wait(100); sent.push('there'); });
  await step('servo, and another robot', async () => { slide(0, 100); await wait(150); sent.length = 0; choose('two'); });
  hand.querySelector('.servo').click();
  await step('a slider before that robot said where its arm is', () => slide(0, 50));
  await step('a slider, and another robot', async () => { arm(0); slide(0, 170); await wait(150); sent.length = 0; choose('one'); arm(1); });
  await step('a slider of that one', () => slide(0, 60));
  await step('reset, and another robot', async () => { arm(0); hand.querySelector('.reset-motor').click(); choose('two'); arm(0); }, 2300);
  await step('an angle typed for the robot before', async () => {
    hand.querySelector('.joint[data-index="0"] > .value').click();
    const { form, input } = { form: hand.querySelector('dialog form'), input: hand.querySelector('dialog input') };
    choose('one'); arm(0);
    input.value = '90'; form.requestSubmit();
  });
  await step('an angle typed', async () => { hand.querySelector('.joint[data-index="0"] > .value').click(); hand.querySelector('dialog input').value = '30'; hand.querySelector('dialog form').requestSubmit(); }, 1900);  // until it is there
  Object.assign(globalThis, { choose, arm, sent });  // for the mouse, below

  const mission = shown.mission, status = { now: 1, skills: [{ name: 'goto', title: 'goto', state: '사용중', since: 0 }, { name: 'home', title: 'home', state: '대기', since: 0 }] };
  text('skills/status', status);
  say('map_markers', { zones: [], markers: [{ name: 'dock', kind: 'dock', pose: { position: { x: 1, y: 1, z: 0 }, orientation: { x: 0, y: 0, z: 0, w: 1 } }, properties: {} }] });
  const skills = await show(mission.menu), press = (text) => [...skills.querySelectorAll('.run button')].find((one) => one.textContent === text).click();
  await step('go nowhere', () => press('goto'));
  await step('go to a marker, the map was never open', () => { skills.querySelector('.goto').value = 'dock'; press('goto'); });
  await step('a skill', () => press('home'));
  await step('stop a skill', () => skills.querySelector('.skill .danger').click());
  await step('stop all', () => skills.querySelector('.stop-all').click());
  const map = await show(mission.main, 'position: absolute; left: 0; top: 0; width: 1200px; height: 600px'), on = pointer(map.querySelector('canvas')), tap = (x, y) => { on('pointerdown', x, y); on('pointerup', x, y); };
  await step('drive without a goal', () => map.querySelector('.drive-cells').click());
  await step('a goal is only planned', () => { map.querySelector('.set-goal').click(); tap(200, 200); tap(250, 200); });
  await step('a press after that', () => tap(300, 300));
  await step('drive', () => map.querySelector('.drive-cells').click());
  await step('stop', () => map.querySelector('.stop').click());
  await step('a goal that was given up', () => { map.querySelector('.set-goal').click(); tap(200, 200); map.querySelector('.cancel').click(); tap(250, 200); });

  const recycle = await show(shown.recycle.menu);
  recycle.showPolicies({ policies: [{ name: 'plain', vla: false, fallback: false }], default: 'plain' });
  await step('recycle', () => recycle.querySelector('.go').click());
  await step('stop recycling', () => recycle.querySelector('.stop').click());
  await step('all the tabs are left', () => { for (const { main, menu } of Object.values(shown)) { main?.disconnected?.(host, main.factory); menu?.disconnected?.(host, menu.factory); } }, 600);
  return got;
};
const server = createServer(async (request, response) => {
  const path = request.url.split('?')[0], html = path === '/t.html';
  const text = html ? '<!doctype html><body>' : await readFile(path === '/panel.js' ? js : viz + path).catch(() => null);
  response.writeHead(text === null ? 404 : 200, { 'content-type': html ? 'text/html' : 'text/javascript' }).end(text);
}).listen(0, '127.0.0.1');
await new Promise((ok) => server.once('listening', ok));
const page = await open('http://127.0.0.1:' + server.address().port + '/t.html');
const got = await page.evaluate('(' + PAGE + ')()');
assert.deepEqual(got, {
  'nothing is open': [],
  'the target is dragged, the panel was never open': [],
  'Execute after the drag': ['moveit/send_goal x=0.22 plan_only=false'],
  'a preview is due': ['moveit/send_goal x=0.22 plan_only=true'],
  stow: ['torque true', 'moveit/send_goal x=0.22 plan_only=false preset=stow'],
  cancel: ['moveit/cancel'],
  'a slider': ['arm_joint_command_teleop'],
  'it is there': [],
  'stop on the way': ['stopArm'],
  'after the stop': [],
  'torque off on the way': ['torque false'],
  'a slider switches its joint on': ['arm/set_torque_joints mask=,1,,,', 'arm_joint_command_teleop'],
  'servo until the arm is there': ['arm/set_torque_joints mask=1,,,,', 'arm_servo/joint_target', 'arm_joint_command_teleop', 'there'],
  'servo, and another robot': [],
  'a slider before that robot said where its arm is': [],
  'a slider, and another robot': [],
  'a slider of that one': ['arm_joint_command_teleop'],
  'reset, and another robot': ['reset all'],
  'an angle typed for the robot before': [],
  'an angle typed': ['arm_joint_command_teleop'],
  'go nowhere': [],
  'go to a marker, the map was never open': ['recycle/start skill=goto marker=dock'],
  'a skill': ['recycle/start skill=home'],
  'stop a skill': ['skills/stop skill=goto'],
  'stop all': ['recycle/stop'],
  'drive without a goal': [],
  'a goal is only planned': ['nav_cell/plan x=-2.24'],
  'a press after that': [],
  drive: ['nav_cell/goto x=-2.24'],
  stop: ['nav/cancel', 'nav_cell/cancel'],
  'a goal that was given up': [],
  recycle: ['recycle/start text=분리수거해 policy=plain'],
  'stop recycling': ['recycle/stop'],
  'all the tabs are left': [],
});
// the mouse holds a slider while another robot is chosen
await page.evaluate("document.querySelector('.joint[data-index=\"0\"] > input').scrollIntoView(); arm(0); 0");
const box = await page.evaluate("(({ x, y, width, height }) => ({ x, y, width, height }))(document.querySelector('.joint[data-index=\"0\"] > input').getBoundingClientRect())");
const mouse = (type, part) => page.send('Input.dispatchMouseEvent', { type, x: box.x + box.width * part, y: box.y + box.height / 2, button: 'left', buttons: type === 'mouseReleased' ? 0 : 1, clickCount: 1 });
const goes = async () => { await page.evaluate('sent.length = 0'); await sleep(200); return page.evaluate('sent.slice()'); };
await mouse('mousePressed', 0.5);
await mouse('mouseMoved', 0.9);
assert.deepEqual(await goes(), ['arm_joint_command_teleop']);
await page.evaluate("choose('one'); arm(0); 0");
await mouse('mouseMoved', 0.95);
await mouse('mouseMoved', 0.8);
assert.deepEqual(await goes(), [], 'the slider is still held');
await mouse('mouseReleased', 0.8);
assert.deepEqual(await goes(), []);
await mouse('mousePressed', 0.7);  // pressed anew
await mouse('mouseReleased', 0.7);
assert.deepEqual(await goes(), ['arm_joint_command_teleop']);
await page.close();
server.close();
console.log('ok');
process.exit(0);
