// 웹 관제 패널 (artifacts/viz/web/multi_control_ws.js) 을 진짜 Chrome 에서, host 만 흉내 내어: 단추 하나에 명령 하나, 탭을 떠나거나 돌아올 때는 아무것도 나가지 않는다.
//   node tests/test_web.mjs [multi_control_ws.js]
import assert from 'node:assert/strict';
import { readFile } from 'node:fs/promises';
import { createServer } from 'node:http';
import { fileURLToPath } from 'node:url';
import { hasChrome, open } from '../../../libs/srf-viz/tests/web/browser.mjs';

const viz = fileURLToPath(new URL('../../../libs/srf-viz/artifacts/web', import.meta.url));
const js = process.argv[2] ?? fileURLToPath(new URL('../artifacts/viz/web/multi_control_ws.js', import.meta.url));
if (!hasChrome()) { console.log('no Chrome: skipped'); process.exit(0); }

// 브라우저 안에서 돈다. sent = 나간 명령 (묻기만 하는 fleet/status 는 asked 로 센다)
const PAGE = async () => {
  const sent = [], wait = (ms) => new Promise((ok) => setTimeout(ok, ms)), words = (what) => (typeof what === 'function' ? what(words) : String(what)), app = document.createElement('div');  // 글 파일이 없는 쪽: 글 대신 키가 보인다
  let asked = 0;
  app.id = 'app';
  app.simpleApplication = { sim: () => ({ t: words, tr: words, say: (node, text, shown = 'textContent') => { node[shown] = words(text); return node; } }) };
  document.body.append(app);
  const host = { window, rpc: async (method, params) => {
    if (method === 'fleet/status') { asked += 1; return { robots: [] }; }
    sent.push([method, params]);
    return { ok: true };
  } };
  const { menu } = (await import('/panel.js')).default.fleet(host), fleet = menu.factory(host), got = {};
  document.body.append(fleet);
  const step = async (name, run) => { sent.length = asked = 0; await run(); await wait(700); got[name] = { sent: [...sent], asked: asked > 0 }; };
  await step('shown', () => menu.connected(host, fleet));
  fleet.querySelector('.policy').value = 'keep';
  fleet.querySelector('.handoff').value = '7';
  for (const button of ['show-plan', 'start', 'home', 'stop']) await step(button, () => fleet.querySelector('.' + button).click());
  await step('left', () => menu.disconnected(host, fleet));
  await step('back', () => menu.connected(host, fleet));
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
const chosen = { policy: 'keep', handoff: 7 };
assert.deepEqual(got, {
  shown: { sent: [], asked: true },
  'show-plan': { sent: [['fleet/plan', chosen]], asked: true },
  start: { sent: [['fleet/run', chosen]], asked: true },
  home: { sent: [['fleet/home', {}]], asked: true },
  stop: { sent: [['fleet/stop', {}]], asked: true },
  left: { sent: [], asked: false },
  back: { sent: [], asked: true },
});
console.log('ok');
process.exit(0);
