// 웹의 "폰으로 팔 움직이기" 탭 (artifacts/viz/web/openarm.js) 을 진짜 Chrome 에서, host 만 흉내 내어: 노드로 나가는 것은 누른 것뿐이다. 다른 App 을 고르거나 탭을 떠나도 스스로 켜거나 바꾸지 않는다.
//   node test_phone_teleop_web.mjs <srf-viz 폴더>
import assert from 'node:assert/strict';
import { readFile } from 'node:fs/promises';
import { createServer } from 'node:http';
import { resolve } from 'node:path';
import { fileURLToPath } from 'node:url';

const viz = resolve(process.argv[2]), built = (path) => fileURLToPath(new URL(path, import.meta.url));
const { hasChrome, open } = await import(viz + '/tests/web/browser.mjs');
if (!hasChrome()) { console.log('no Chrome: skipped'); process.exit(0); }

const PAGE = async () => {
  const sent = [], topics = {}, body = document.createElement('div'), app = document.createElement('div'), wait = (ms) => new Promise((ok) => setTimeout(ok, ms));
  const words = (what) => (typeof what === 'function' ? what(words) : String(what));  // 글 파일이 없는 쪽: 글 대신 키가 보인다
  app.id = 'app';
  app.simpleApplication = { sim: () => ({ t: words, tr: words, say: (node, text, shown = 'textContent') => { node[shown] = words(text); return node; } }) };
  document.body.append(body, app);
  customElements.define('srf-viz-attitude', class extends HTMLElement { set() {} });  // 진짜 화면은 srf-viz 가 준다
  const told = () => { const all = new Set(); return { subscribe: (one) => { all.add(one); return { unsubscribe: () => all.delete(one) }; }, next: (value) => { for (const one of all) one(value); } }; };
  const references = told();
  let star = 'A';
  const host = {
    window, references, targetChanges: told(), reference: () => star, toast() {}, plugin: () => undefined,
    onTopic: (name, callback) => { (topics[name] ??= []).push(callback); }, latest: () => undefined, urdfTransforms: () => null, urdfVisuals: () => [],
    async rpc(method) { sent.push(method + ' ' + star); return {}; },
    async setParameters(node, values) { sent.push(JSON.stringify(values) + ' ' + star); return { results: [{ successful: true }] }; },
  };
  const { main } = (await import('/openarm.js')).default.iphone_imu_arm_teleop(host, { options: { left: 'left_controller', right: 'right_controller' } }), tab = main.factory;
  const say = (state, more = {}) => { for (const one of topics.diagnostics) one({ header: { stamp: 1 }, status: [{ name: 'iPhone arm teleop', level: 0, message: 'off: why', values: Object.entries({ state, sensitivity: '1.2', max_speed: '0.5', ...more }).map(([key, value]) => ({ key, value })) }] }); };
  const choose = (name) => { star = name; references.next(name); }, press = (css) => tab.querySelector(css).click();
  const slide = () => { const slider = tab.querySelector('[name=sensitivity]'); slider.value = 1.5; slider.dispatchEvent(new Event('change', { bubbles: true })); };
  const open = () => main.connected(host, tab), away = () => main.disconnected(host, tab);
  const seen = () => [tab.querySelector('.state').textContent, tab.querySelector('.problem').textContent, tab.querySelector('[name=sensitivity]').value];
  say('inactive');  // 탭을 열기 전에 온 것
  Object.assign(globalThis, { choose, say, sent });
  body.append(tab);
  open();
  await wait(100);  // 요소의 몸은 조금 뒤에 생긴다
  const got = { 'what was said before the tab was open': seen() };
  const steps = {
    'start': () => press('.start'),
    'start while they follow': () => { say('active'); press('.start'); },
    'stop while they follow': () => { say('active'); press('.stop'); },
    'stop while nobody says anything': () => { choose('B'); choose('A'); press('.stop'); },
    'a slider': slide,
    'another App: nothing by itself': () => { say('active'); choose('B'); },
    'another App: no start before it has said that it stands': () => { choose('B'); press('.start'); },
    'the tab is left and opened again': async () => { say('active'); away(); await wait(50); open(); },
    'another App while the tab is away': async () => { say('active'); away(); choose('B'); await wait(50); open(); press('.start'); },
  };
  for (const [name, step] of Object.entries(steps)) {
    choose('A');
    say('inactive');
    sent.length = 0;
    await step();
    await wait(50);
    got[name] = [...sent];
  }
  return got;
};
const files = { '/openarm.js': built('../artifacts/viz/web/openarm.js'), '/openarm_srf.js': built('../../../libs/openarm-srf/artifacts/viz/web/openarm_srf.js') };
const server = createServer(async (request, response) => {
  const path = request.url.split('?')[0], html = path.endsWith('.html');
  const text = html ? '<!doctype html><body>' : await readFile(files[path] ?? viz + '/artifacts/web' + path).catch(() => null);
  response.writeHead(text === null ? 404 : 200, { 'content-type': html ? 'text/html' : 'text/javascript' }).end(text);
}).listen(0, '127.0.0.1');
await new Promise((ok) => server.once('listening', ok));
const page = await open('http://127.0.0.1:' + server.address().port + '/t.html');
const got = await page.evaluate('(' + PAGE + ')()');
// 진짜 마우스로 슬라이더를 쥔 채 다른 App 을 고르고 뗀다
const mouse = (type, x, y) => page.send('Input.dispatchMouseEvent', { type, x, y, button: 'left', buttons: type === 'mouseReleased' ? 0 : 1, clickCount: 1 });
for (const to of ['A', 'B']) {
  const [x, y] = await page.evaluate("choose('A'); say('inactive'); sent.length = 0; (() => { const { left, top, width, height } = document.querySelector('[name=sensitivity]').getBoundingClientRect(); return [left + width / 2, top + height / 2]; })()");
  await mouse('mousePressed', x, y);
  await mouse('mouseMoved', x + 30, y);
  if (to !== 'A') await page.evaluate(`choose('${to}'); say('inactive'); 0`);
  await mouse('mouseMoved', x + 40, y);
  await mouse('mouseReleased', x + 40, y);
  got['a slider held, let go at ' + to] = await page.evaluate('sent.map((one) => one.slice(0, 14) + one.slice(-2))');
}
await page.close();
server.close();
assert.deepEqual(got, {
  'what was said before the tab was open': ['teleop.off', 'why', '1.2'],
  'start': ['teleop/start A'],
  'start while they follow': [],
  'stop while they follow': ['teleop/stop A'],
  'stop while nobody says anything': ['teleop/stop A'],
  'a slider': ['{"sensitivity":1.5} A'],
  'another App: nothing by itself': [],
  'another App: no start before it has said that it stands': [],
  'the tab is left and opened again': [],
  'another App while the tab is away': [],
  'a slider held, let go at A': ['{"sensitivity" A'],
  'a slider held, let go at B': [],
});
assert.deepEqual(page.troubles.filter((one) => !one.includes('favicon')), []);
console.log('ok');
process.exit(0);
