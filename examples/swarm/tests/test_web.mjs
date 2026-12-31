// The console of the flock (artifacts/viz/web/swarm.js) in a real Chrome, only the host is played: what goes to the leaders, and that nothing goes out any more for what was still held (the launch button, an order button, a finger, the line of the right button, the move mode) when a stop was pressed, the tab was left or the window lost the keyboard.
//   node tests/test_web.mjs [swarm.js]
import assert from 'node:assert/strict';
import { readFile } from 'node:fs/promises';
import { createServer } from 'node:http';
import { fileURLToPath } from 'node:url';
import { hasChrome, open, sleep } from '../../../libs/srf-viz/tests/web/browser.mjs';

const viz = fileURLToPath(new URL('../../../libs/srf-viz/artifacts/web', import.meta.url));
const js = process.argv[2] ?? fileURLToPath(new URL('../artifacts/viz/web/swarm.js', import.meta.url));
if (!hasChrome()) { console.log('no Chrome: skipped'); process.exit(0); }

// runs in the browser. sent = what the leaders are told
const PAGE = async () => {
  const sent = [], topics = {}, wait = (ms) => new Promise((ok) => setTimeout(ok, ms)), words = (what) => (typeof what === 'function' ? what(words) : String(what)), app = document.createElement('div');  // no texts here: the keys are seen
  app.id = 'app';
  app.simpleApplication = { sim: () => ({ t: words, tr: words, say: (node, text, shown = 'textContent') => { node[shown] = words(text); return node; } }) };
  document.body.append(app);
  const say = (name, message, origin = 'leader1#1') => { for (const heard of topics[name] ?? []) heard({ data: JSON.stringify(message) }, origin); };
  const host = {
    window, subscribe: (name, heard) => { (topics[name] ??= []).push(heard); }, toast() {}, view: () => ({ activate() {} }),
    publishString(where, text, { moves = false } = {}) {
      const order = JSON.parse(text), [topic, ...to] = where.split('\0');
      if (moves !== (topic === 'swarm/order' && !order.freeze && !order.pause)) sent.push('the wrong mark of what moves: ' + text);  // a marked one that comes after a stop is dropped
      if (topic === 'swarm/check') {
        const ends = order.scenes.map(({ points }) => points.flat());
        setTimeout(() => say('swarm/preview', { id: order.id, step: 1, duration: ends.length, legs: ends.map((_, scene) => ({ scene, depart: scene, arrive: scene + .5, leave: scene + 1 })), tracks: [...ends, ends[0]], nearest: [.6], fastest: [1] }));
      } else sent.push(`${order.freeze ? 'stop' : 'fly ' + order.scenes.length} ${order.units.length} to ${to}`);
    },
  };
  Element.prototype.setPointerCapture = () => {};
  const swarm = (await import('/panel.js')).default.swarm(host), room = document.createElement('div'), page = swarm.main.factory;
  room.style.cssText = 'position: absolute; left: 0; top: 0; width: 1200px; height: 700px';
  document.body.append(room);
  room.append(page);
  const enter = () => { room.hidden = false; swarm.main.connected?.(host, page); }, leave = () => { room.hidden = true; swarm.main.disconnected?.(host, page); };
  enter();
  const units = Object.fromEntries([-3, -1, 1, 3].map((x, i) => ['drone' + (i + 1), { p: [x, 0, 2], goal: [x, 0, 2], home: [x, 0, 0], age: 0, light: [1, 1, 1], led: [1, 1, 1], battery: .9, voltage: 4 }]));
  const silent = new Set();
  setInterval(() => { if (!silent.has(1)) say('swarm/command', { leader: 'leader1', units }); if (!silent.has(2)) say('swarm/command', { leader: 'leader2', units: {} }, 'leader2#1'); }, 100);
  await wait(400);

  const find = (css) => page.querySelector(css), press = (name) => find(`[data-press="${name}"]`).click(), key = (key) => document.body.dispatchEvent(new KeyboardEvent('keydown', { key, bubbles: true, cancelable: true }));
  const pointer = (node, type, x = 0, y = 0, button = 0) => node.dispatchEvent(new PointerEvent(type, { bubbles: true, cancelable: true, pointerId: 1, button, clientX: x, clientY: y }));
  const launch = find('.launch'), field = find('.sw-field > canvas'), { left, top, width, height } = field.getBoundingClientRect(), y = top + height * .8;
  const held = {
    launch: { take: () => pointer(launch, 'pointerdown'), give: () => pointer(launch, 'pointerup'), cancel: () => pointer(launch, 'pointercancel') },
    enter: { take: () => launch.dispatchEvent(new KeyboardEvent('keydown', { key: 'Enter', bubbles: true })), give: () => launch.dispatchEvent(new KeyboardEvent('keyup', { key: 'Enter', bubbles: true })), cancel: () => launch.dispatchEvent(new FocusEvent('blur')) },
    line: { take: () => { pointer(field, 'pointerdown', left + width * .3, y, 2); pointer(field, 'pointermove', left + width * .7, y, 2); }, give: () => pointer(field, 'pointerup', left + width * .7, y, 2), cancel: () => pointer(field, 'pointercancel') },
  };
  press('all');
  press('page-draw');
  await wait(1200);  // the check of the show
  const got = {};
  for (const [name, { take, give, cancel }] of Object.entries(held)) {
    const does = { 'nothing': () => {}, 'space': () => key(' '), 'stop all': () => press('stop-all'), 's': () => key('s'), 'the tab is left': leave, 'the window is left': () => window.dispatchEvent(new Event('blur')), 'cancelled': cancel };
    for (const [what, act] of Object.entries(does)) {
      sent.length = 0;
      take();
      await wait(200);
      act();
      const now = [...sent];  // a stop goes out in the press itself
      await wait(900);
      give();
      await wait(50);
      got[`${name}, ${what}`] = [now, sent.slice(now.length)];
      if (what === 'the tab is left') enter();
    }
  }
  for (const css of ['.speed', '.loop', '.words']) {
    sent.length = 0;
    find(css).dispatchEvent(new KeyboardEvent('keydown', { key: ' ', bubbles: true, cancelable: true }));
    got[`space on ${css}`] = [...sent];
  }
  sent.length = 0;
  leave();
  key(' ');
  key('g');
  got['keys in another tab'] = [...sent];
  enter();
  press('page-orders');
  // for the real mouse and fingers below
  globalThis.test = { sent, silent, units, say, key, press, choose() { press('all'); }, take(mode) { if (find(`[data-press="${mode}"]`).disabled) throw Error(mode + ' sleeps'); press(mode); }, middle(css) { const box = find(css).getBoundingClientRect(); return [box.left + box.width / 2, box.top + box.height * .7]; } };
  return got;
};
const server = createServer(async (request, response) => {
  const path = request.url.split('?')[0], html = path === '/t.html';
  const text = html ? '<!doctype html><link rel="icon" href="data:,"><body>' : await readFile(path === '/panel.js' ? js : viz + path).catch(() => null);
  response.writeHead(text === null ? 404 : 200, { 'content-type': html ? 'text/html' : 'text/javascript' }).end(text);
}).listen(0, '127.0.0.1');
await new Promise((ok) => server.once('listening', ok));
const page = await open('http://127.0.0.1:' + server.address().port + '/t.html');
const got = await page.evaluate('(' + PAGE + ')()');
const middle = (css) => page.evaluate(`test.middle(${JSON.stringify(css)})`), field = await middle('.sw-field > canvas'), sent = async () => { await sleep(100); return page.evaluate('test.sent.splice(0)'); };
const mouse = (type, [x, y]) => page.send('Input.dispatchMouseEvent', { type, x, y, button: 'left', buttons: type === 'mousePressed' ? 1 : 0, clickCount: 1 });
const fingers = (type, ...points) => page.send('Input.dispatchTouchEvent', { type, touchPoints: points.map(([x, y], id) => ({ x, y, id })) });
const real = async (name, mode, ...acts) => {  // what went out after each act
  await sleep(250);
  await page.evaluate('test.choose()');
  await sleep(300);  // the buttons wake up when drones are chosen
  if (mode) await page.evaluate(`test.take(${JSON.stringify(mode)})`);
  await sent();
  got[name] = [];
  for (const act of acts) { await act(); got[name].push(...await sent(), '|'); }
};
const press = (name) => async () => mouse('mousePressed', await middle(`[data-press="${name}"]`)), lift = (name) => async () => mouse('mouseReleased', await middle(`[data-press="${name}"]`)), space = () => page.evaluate("test.key(' ')");
const beside = [field[0] + 60, field[1]];
await real('an order button', '', press('up'), lift('up'));
await real('an order button is held, space', '', press('up'), space, lift('up'), press('up'), lift('up'));
await real('the stop button is held, space', '', press('stop-all'), space, lift('stop-all'));
await real('move mode', 'move', () => mouse('mousePressed', field), () => mouse('mouseReleased', field));
for (const mode of ['move', 'patrol']) await real(`${mode} mode, space`, mode, space, () => mouse('mousePressed', field), () => mouse('mouseReleased', field));
await real('a finger in move mode', 'move', () => fingers('touchStart', field), () => fingers('touchEnd'));
await real('a finger in move mode is held, space', 'move', () => fingers('touchStart', field), space, () => fingers('touchEnd'));
await real('two fingers in move mode', 'move', () => fingers('touchStart', field), () => fingers('touchStart', field, beside), () => fingers('touchMove', field, [beside[0] + 60, beside[1]]), () => fingers('touchEnd', field), () => fingers('touchEnd'), () => fingers('touchStart', field), () => fingers('touchEnd'));
await page.evaluate('test.units.drone5 = { ...test.units.drone4, p: [5, 0, 2], goal: [5, 0, 2], home: [5, 0, 0] }');
await sleep(300);
await page.evaluate('delete test.units.drone5');
await sleep(5500);  // it is not on the screen any more
await real('a drone is gone', '', press('up'), lift('up'), space);
await page.evaluate('test.say("swarm/plans", [{ id: "a", units: ["drone1", "drone6"], scenes: [], start: 0 }])');
await real('a drone is only in a plan', '', space);
await page.evaluate('test.press("none"), test.silent.add(2)');
await sleep(1200);
await real('a leader is silent', '', press('up'), lift('up'), space);
await page.evaluate('test.silent.add(1)');
await sleep(1200);
await real('all the leaders are silent', '', press('up'), lift('up'), space);
await page.close();
server.close();
const all = 'leader1#1,leader2#1', stop = [['stop 4 to ' + all], []], nothing = [[], []];
const dropped = { 'space': stop, 'stop all': stop, 's': stop, 'the tab is left': nothing, 'the window is left': nothing, 'cancelled': nothing };
const one = `fly 1 4 to ${all}`, halt = 'stop 4 to ' + all, haltFive = 'stop 5 to ' + all, haltSix = 'stop 6 to ' + all;
const flies = { launch: `fly 4 4 to ${all}`, enter: `fly 4 4 to ${all}`, line: `fly 1 4 to ${all}` };
assert.deepEqual(got, {
  ...Object.fromEntries(Object.entries(flies).flatMap(([name, order]) => Object.entries({ 'nothing': [[], [order]], ...dropped }).map(([what, wanted]) => [`${name}, ${what}`, wanted]))),
  'space on .speed': stop[0], 'space on .loop': stop[0], 'space on .words': [],  // a space in a text is a space
  'keys in another tab': [],
  'an order button': ['|', one, '|'],
  'an order button is held, space': ['|', halt, '|', '|', '|', one, '|'],
  'the stop button is held, space': ['|', halt, '|', halt, '|'],
  'move mode': [one, '|', '|'],
  'move mode, space': [halt, '|', '|', '|'],
  'patrol mode, space': [halt, '|', '|', '|'],
  'a finger in move mode': ['|', one, '|'],
  'a finger in move mode is held, space': ['|', halt, '|', '|'],
  'two fingers in move mode': ['|', '|', '|', '|', '|', '|', one, '|'],  // the mode is still on: one finger after them sends
  'a drone is gone': ['|', one, '|', haltFive, '|'],  // it may come back and fly on
  'a drone is only in a plan': [haltSix, '|'],  // it was silent before the screen was opened
  'a leader is silent': ['|', 'fly 1 4 to leader1#1', '|', haltSix, '|'],
  'all the leaders are silent': ['|', '|', haltSix, '|'],
});
assert.deepEqual(page.troubles, []);
console.log('ok');
process.exit(0);
