// The web panel and map of the formation (artifacts/viz/web/multi_snake_formation_driving.js) in a real Chrome, only the host is played: a press is one command to one robot, and nothing goes out by itself, for a pick that was given up, or when a tab is left.
//   node tests/test_web.mjs [multi_snake_formation_driving.js]
import assert from 'node:assert/strict';
import { readFile } from 'node:fs/promises';
import { createServer } from 'node:http';
import { fileURLToPath } from 'node:url';
import { hasChrome, open } from '../../../libs/srf-viz/tests/web/browser.mjs';

const viz = fileURLToPath(new URL('../../../libs/srf-viz/artifacts/web', import.meta.url));
const js = process.argv[2] ?? fileURLToPath(new URL('../artifacts/viz/web/multi_snake_formation_driving.js', import.meta.url));
if (!hasChrome()) { console.log('no Chrome: skipped'); process.exit(0); }

// runs in the browser. sent = the commands that went out (map and status are only asked)
const PAGE = async () => {
  const sent = [], wait = (ms) => new Promise((ok) => setTimeout(ok, ms)), words = (what) => (typeof what === 'function' ? what(words) : String(what)), app = document.createElement('div');  // no texts here: the keys are seen
  app.id = 'app';
  app.simpleApplication = { sim: () => ({ t: words, tr: words, say: (node, text, shown = 'textContent') => { node[shown] = words(text); return node; } }) };
  document.body.append(app);
  const lab = { name: 'lab', width: 100, height: 100, resolution: 0.1, x: 0, y: 0, cells: [0, 10000], zones: [] };
  const robot = (id, name, number) => ({ app: id, name, number, map: true, pose: { x: 5, y: 5, yaw: 0 }, home: { x: 5, y: 5, yaw: 0 }, state: 'waiting', automatic: false });
  const status = { running: false, blocked: '', note: '', robots: [robot('1', 'ant', 1), robot('2', 'bee', 2)], chargers: [], map_errors: {}, batteries: {} };
  const host = {
    window, router: { getSearchParams: () => new URLSearchParams(), replaceUpsertSearchParam() {} }, onTopic() {}, plugin: () => null, apps: () => [], view: () => null,
    rpc: async (method, params) => {
      if (method === 'formation/map') return lab;
      if (method === 'formation/status') return status;
      sent.push([method.slice('formation/'.length), params]);
      return { ok: true, error: '' };
    },
  };
  const { main, menu } = (await import('/panel.js')).default.formation(host), room = document.createElement('div'), side = document.createElement('div');
  Element.prototype.setPointerCapture = () => {};
  room.style.cssText = 'position: absolute; left: 0; top: 0; width: 800px; height: 800px';
  document.body.append(room, side);
  side.append(menu.factory);
  menu.connected(host, menu.factory);
  await wait(300);
  const press = (name, css) => [...side.querySelectorAll('.badge')].map((badge) => badge.closest('.head').parentElement).find((row) => row.querySelector('b').textContent === name).querySelector(css).click();
  const mission = (css) => side.querySelector('.mission ' + css).click();
  const at = (type, x, y, finger = 1, button = 0) => room.querySelector('canvas').dispatchEvent(new PointerEvent(type, { bubbles: true, pointerId: finger, button, clientX: x, clientY: y }));
  const touch = (x = 400, y = 400, x2 = x, y2 = y) => { at('pointerdown', x, y); at('pointermove', x2, y2); at('pointerup', x2, y2); };
  const steps = {
    'picked before the map was opened': async () => { press('ant', '.place'); const both = main.factory(host); room.append(both); main.connected(host, both); await wait(300); touch(); },
    'a press on the map': () => touch(),
    start: () => mission('.start'), stop: () => mission('.stop'), home: () => mission('.home'),
    'a place with a heading': () => { press('bee', '.place'); touch(400, 400, 400, 300); },
    'a second press after that': () => touch(),
    'an initial pose': () => { press('bee', '.pose'); touch(); },
    'given up': () => { press('ant', '.place'); press('ant', '.place'); touch(); },
    'the browser took the finger': () => { press('ant', '.place'); at('pointerdown', 400, 400); at('pointercancel', 400, 400); at('pointerup', 400, 400); press('ant', '.place'); },
    'stop while a place is picked': () => { press('ant', '.place'); mission('.stop'); touch(); },
    'stop while the finger is on the map': () => { press('ant', '.place'); at('pointerdown', 400, 400); mission('.stop'); at('pointerup', 400, 400); },
    'home while a place is picked': () => { press('ant', '.place'); mission('.home'); touch(); },
    'two fingers while a place is picked': () => { press('ant', '.place'); at('pointerdown', 400, 400); at('pointerdown', 500, 500, 2); at('pointerup', 500, 500, 2); at('pointerup', 400, 400); },
    'then one finger, but the right button first': () => { at('pointerdown', 400, 400, 1, 2); at('pointerup', 400, 400, 1, 2); touch(400, 400); },
    'automatic while a place is picked': () => { press('ant', '.place'); press('ant', '.auto'); touch(); },
    'the last picked robot': () => { press('ant', '.place'); press('bee', '.place'); touch(); },
    'the tabs are left and shown again': async () => { menu.disconnected(host); main.disconnected(host); await wait(500); main.connected(host); menu.connected(host); touch(); },
  };
  const got = {};
  for (const [name, step] of Object.entries(steps)) {
    sent.length = 0;
    await step();
    await wait(300);
    got[name] = sent.map(([method, { app: to, x, y, heading, yaw }]) => [method, to, ...[x, y, heading, yaw].filter((value) => value !== undefined).map((value) => Math.round(value * 10) / 10)].filter((one) => one !== undefined).join(' '));
  }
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
await page.close();
server.close();
assert.deepEqual(got, {
  'picked before the map was opened': ['go_to 1 5 5'],
  'a press on the map': [],
  start: ['start'], stop: ['stop'], home: ['home'],
  'a place with a heading': ['go_to 2 5 5 1.6'],
  'a second press after that': [],
  'an initial pose': ['initial_pose 2 5 5 0'],
  'given up': [],
  'the browser took the finger': [],
  'stop while a place is picked': ['stop'],
  'stop while the finger is on the map': ['stop'],
  'home while a place is picked': ['home'],
  'two fingers while a place is picked': [],
  'then one finger, but the right button first': ['go_to 1 5 5'],
  'automatic while a place is picked': ['go_by_itself 1'],
  'the last picked robot': ['go_to 2 5 5'],
  'the tabs are left and shown again': [],
});
console.log('ok');
process.exit(0);
