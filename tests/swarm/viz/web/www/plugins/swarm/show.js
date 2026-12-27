import { say, t, tr } from '../../i18n.js';
import { element } from '../util.js';
import { W, H, blank, cut, picture, writing, sample } from './pictures.js';
import { FENCE } from './field.js';

// 드론쇼: 장면 만들기 → 조장이 계산으로 날려 본 것 (swarm/check → swarm/preview) → 점검표가 모두 통과해야 이륙 → 시간표
const SPACING = 0.75;             // m: 그림의 점 사이 (조장은 0.6 보다 가까운 것을 거절한다)
const FLOOR = 1.2, CEILING = 25;  // m
export const SAFE = 0.45;         // m: 가는 길에서 가장 가까운 두 드론. 드론 반지름 0.16 의 2√2 배

export const button = (label, run, name = '') => { const b = element('button', name, label); b.type = 'button'; b.addEventListener('click', run); return b; };
const round = (p) => p.map((v) => Math.round(v * 1000) / 1000);
const clock = (s) => `${Math.floor(s / 60)}:${(s % 60).toFixed(1).padStart(4, '0')}`;

export class Show {
  constructor(app) {
    this.app = app;
    this.film = ['heart', 'rocket', 'star', 'smile'].map((name) => ({ image: picture(name), hold: 4, dots: {} }));
    this.speed = 2; this.loop = true; this.version = 0;
    this.plan = null;    // {id, order, from, seen?, refused?}: 마지막으로 점검시킨 것
    this.flying = null;  // 그것이 떠 있으면 조장이 알려 준 계획
    this.cursor = null;  // s: 시간표를 끌어 미리 보는 때
    this.buildEditor(); this.buildTimeline();
  }

  // ---- 편집 ----
  buildEditor() {
    this.photo = null;  // 넣은 사진 그대로: 다듬는 값을 바꾸면 여기서 다시
    const page = this.page = element('div', 'sw-page'), paper = this.paper = blank(), ink = paper.getContext('2d');
    paper.className = 'sw-paper';
    this.dots = blank(); this.dots.className = 'sw-dots'; this.words = element('h4');
    const color = element('input'), text = element('input'), file = element('input'), open = element('input');
    color.type = 'color'; color.value = '#ff5bd1'; say(color, t('swarm.draw.color'), 'title');
    text.type = 'text'; text.maxLength = 12; say(text, t('swarm.draw.text'), 'placeholder');
    for (const [input, accept] of [[file, 'image/*'], [open, '.json,application/json']]) input.type = 'file', input.accept = accept, input.style.display = 'none';
    const keep = element('input'), outline = element('input'), rub = element('input'), box = (input, words) => { const e = element('label', 'sw-line'); input.type = 'checkbox'; e.append(input, element('span', '', words)); return e; };
    keep.type = 'range'; keep.min = 5; keep.max = 200; keep.value = 60; say(keep, t('swarm.draw.background'), 'title'); outline.checked = true;
    let pen = null;
    const spot = (e) => { const r = paper.getBoundingClientRect(); return [(e.clientX - r.left) * W / r.width, (e.clientY - r.top) * H / r.height]; };
    paper.addEventListener('pointerdown', (e) => { paper.setPointerCapture(e.pointerId); pen = spot(e); ink.globalCompositeOperation = rub.checked ? 'destination-out' : 'source-over'; ink.fillStyle = color.value; ink.beginPath(); ink.arc(...pen, 5, 0, 7); ink.fill(); });
    paper.addEventListener('pointermove', (e) => { if (!pen) return; const next = spot(e); ink.strokeStyle = color.value; ink.lineWidth = 10; ink.lineCap = 'round'; ink.beginPath(); ink.moveTo(...pen); ink.lineTo(...next); ink.stroke(); pen = next; });
    const wipe = () => { ink.globalCompositeOperation = 'source-over'; ink.clearRect(0, 0, W, H); };
    const refine = () => { if (!this.photo) return; wipe(); ink.drawImage(cut(this.photo, +keep.value, outline.checked), 0, 0); this.sketch(); };
    paper.addEventListener('pointerup', () => { pen = null; this.photo = null; this.sketch(); });
    text.addEventListener('input', () => { this.photo = null; wipe(); if (text.value.trim()) ink.drawImage(writing(text.value.trim(), color.value), 0, 0); this.sketch(); });
    const fit = async (source) => { const image = await createImageBitmap(source), k = Math.min(W / image.width, H / image.height), out = blank(); out.getContext('2d').drawImage(image, (W - image.width * k) / 2, (H - image.height * k) / 2, image.width * k, image.height * k); return out; };
    this.load = async (blob) => {  // 파일 고르기 · 끌어다 놓기 · 붙여넣기
      try { this.photo = await fit(blob); } catch { return this.app.host.toast(t('swarm.draw.not_a_picture')); }
      text.value = ''; refine(); this.fly.scrollIntoView({ block: 'nearest' });
    };
    file.addEventListener('change', () => { if (file.files[0]) this.load(file.files[0]); file.value = ''; });
    keep.addEventListener('input', refine); outline.addEventListener('change', refine);
    open.addEventListener('change', async () => {
      try {
        const given = JSON.parse(await open.files[0].text()), film = [];
        if (!Array.isArray(given.scenes) || !given.scenes.length || given.scenes.length > 30) throw 0;
        for (const one of given.scenes) {
          const [, bytes] = /^data:image\/png;base64,([A-Za-z0-9+/=]+)$/.exec(one.image);
          film.push({ image: await fit(new Blob([Uint8Array.from(atob(bytes), (c) => c.charCodeAt(0))], { type: 'image/png' })), hold: Math.min(600, Math.max(0, +one.hold || 0)), dots: {} });
        }
        this.film = film; this.loop = !!given.loop; this.speed = Math.min(3, Math.max(.5, +given.speed || 2)); speed.value = this.speed; loop.checked = this.loop; this.changed();
      } catch { this.app.host.toast(t('swarm.draw.not_a_show')); }
      open.value = '';
    });
    const save = () => { const a = element('a'), url = URL.createObjectURL(new Blob([JSON.stringify({ speed: this.speed, loop: this.loop, scenes: this.film.map((one) => ({ image: one.image.toDataURL(), hold: one.hold })) })], { type: 'application/json' })); a.href = url; a.download = 'show.json'; a.click(); setTimeout(() => URL.revokeObjectURL(url), 1000); };
    const line = (...items) => { const e = element('div', 'sw-line'); e.append(...items); return e; };
    const draw = element('div', 'sw-film'), scenes = element('div'), check = element('div');
    draw.append(element('h4', '', t('swarm.draw.paper')), paper, line(text, color), line(button(t('swarm.draw.file'), () => file.click()), button(t('swarm.draw.clear'), () => { wipe(); this.photo = null; text.value = ''; this.sketch(); }), box(rub, t('swarm.draw.rub'))), line(element('span', 'sw-dim', t('swarm.draw.background')), keep, box(outline, t('swarm.draw.outline'))), this.words, this.dots, line(this.fly = button(t('swarm.draw.now'), () => this.now(paper), 'go'), button(t('swarm.draw.add'), () => { if (this.film.length >= 30) return; const image = blank(); image.getContext('2d').drawImage(paper, 0, 0); this.film.push({ image, hold: 4, dots: {} }); this.changed(); this.app.host.toast(t('swarm.draw.added', this.film.length)); })), file, open);
    this.strip = element('div', 'sw-film');
    const speed = element('input'), loop = element('input'), tell = this.tell = element('span', 'sw-num'), label = element('label', 'sw-line');
    speed.type = 'range'; speed.min = .5; speed.max = 3; speed.step = .1; speed.value = this.speed; say(speed, t('swarm.draw.speed'), 'title'); loop.type = 'checkbox'; loop.checked = this.loop;
    speed.addEventListener('input', () => { this.speed = +speed.value; this.changed(); }); loop.addEventListener('change', () => { this.loop = loop.checked; this.changed(); });
    label.append(loop, element('span', '', t('swarm.draw.loop')));
    scenes.append(element('h4', '', t('swarm.draw.scenes')), this.strip, line(element('span', 'sw-dim', t('swarm.draw.speed')), speed, tell), line(label, element('span', 'gap'), button(t('swarm.draw.open'), () => open.click()), button(t('swarm.draw.save'), save)));
    scenes.style.cssText = 'display:flex;flex-direction:column;gap:6px';
    this.list = element('div', 'sw-check'); this.go = element('button', 'go', t('swarm.show.launch')); this.go.type = 'button'; say(this.go, t('swarm.show.hold_to_launch'), 'title'); this.go.style.width = '100%'; this.go.style.marginTop = '7px';
    // 길게 눌러야 뜬다 (마우스 · Enter)
    let held = 0;
    const down = () => { if (this.go.disabled || held) return; this.go.classList.add('held'); held = setTimeout(() => { up(); this.launch(); }, 800); }, up = () => { clearTimeout(held); held = 0; this.go.classList.remove('held'); };
    this.go.addEventListener('contextmenu', (e) => e.preventDefault());  // 휴대폰의 길게 누르기
    this.go.addEventListener('pointerdown', down); for (const name of ['pointerup', 'pointerleave', 'pointercancel', 'blur', 'keyup']) this.go.addEventListener(name, up);
    this.go.addEventListener('keydown', (e) => { if (e.key === 'Enter') { e.preventDefault(); if (!e.repeat) down(); } });
    check.append(element('h4', '', t('swarm.show.checklist')), this.list, this.go);
    draw.classList.add('sw-new');
    page.append(check, scenes);
    this.drawing = element('div', 'sw-page'); this.drawing.append(draw);  // 내 그림: 따로 한 쪽
    this.choose = () => file.click();
    this.changed();
  }
  changed() {
    this.version++; this.tell.textContent = `${this.speed.toFixed(1)} m/s`;
    this.strip.replaceChildren(...this.film.map((one, i) => {
      const row = element('div', 'sw-scene'), hold = element('input'), box = element('label', 'sw-line');
      row.draggable = true; hold.type = 'number'; hold.min = 0; hold.max = 600; hold.step = 1; hold.value = one.hold; say(hold, t('swarm.draw.hold'), 'title');
      hold.addEventListener('change', () => { one.hold = Math.min(600, Math.max(0, +hold.value || 0)); this.changed(); });
      box.append(hold, element('span', 'sw-dim', t('swarm.draw.seconds')));
      row.append(element('span', 'sw-dim', `${i + 1}`), one.image, box, button('✕', () => { this.film.splice(i, 1); this.changed(); }));
      say(row.lastChild, t('swarm.draw.remove'), 'title'); row.lastChild.style.padding = '2px';
      row.addEventListener('dragstart', (e) => { this.moving = i; e.dataTransfer.effectAllowed = 'move'; });
      row.addEventListener('dragover', (e) => { if (this.moving == null) return; e.preventDefault(); row.classList.add('over'); }); row.addEventListener('dragleave', () => row.classList.remove('over')); row.addEventListener('dragend', () => { this.moving = null; });
      row.addEventListener('drop', (e) => { e.preventDefault(); if (this.moving == null) return; this.film.splice(i, 0, ...this.film.splice(this.moving, 1)); this.moving = null; this.changed(); });
      return row;
    }));
  }

  // 그림 한 장 → 장면. 고른 드론의 가운데에, 남쪽 (관객) 에서 바로 보이게 세운다
  scene(one, names) {
    const dots = one.dots[names.length] ??= sample(one.image, names.length) || 'none';
    if (dots === 'none') return null;
    const k = SPACING / dots.size, low = Math.min(...dots.points.map((p) => p[1])), c = this.app.middle(names).map((v) => Math.round(v));
    return { points: dots.points.map((p) => round([c[0] + p[0] * k, c[1], FLOOR + (p[1] - low) * k])), colors: dots.colors.map(round), hold: one.hold };
  }
  // 그림판이 드론으로는 어떻게 보이나: 띄우기 전에. 고른 것이 없으면 모두로 센다
  sketch() {
    const names = this.app.chosen(), n = names.length || this.app.state.drones.size, seen = n ? sample(this.paper, n) : null, g = this.dots.getContext('2d');
    this.drawnFor = n; this.fly.disabled = !seen;
    g.clearRect(0, 0, W, H); say(this.words, t('swarm.draw.with_drones', n));
    if (!seen) return;
    seen.points.forEach(([x, y], i) => { const at = [W / 2 + x, H / 2 - y], c = seen.colors[i].map((v) => Math.round(v * 255)).join(), glow = g.createRadialGradient(...at, 0, ...at, 7); glow.addColorStop(0, `rgb(${c})`); glow.addColorStop(.3, `rgba(${c},.8)`); glow.addColorStop(1, `rgba(${c},0)`); g.fillStyle = glow; g.beginPath(); g.arc(...at, 7, 0, 7); g.fill(); });
  }
  // 그림 하나를 바로. 고른 것이 없으면 모두로
  now(image) {
    if (!this.app.chosen().length) this.app.pickAll();
    const names = this.app.chosen(), scene = names.length && this.scene({ image, hold: 0, dots: {} }, names);
    if (scene) this.app.send(names, [scene], { speed: 2 }), this.app.look(scene.points); else this.app.host.toast(names.length ? t('swarm.draw.too_little') : t('swarm.order.choose_first'));
  }

  // ---- 점검 ----
  update(open, drawing) {  // 0.2 초마다
    const { app } = this, names = app.chosen();
    if (drawing && this.drawnFor !== (names.length || app.state.drones.size)) this.sketch();
    if (!open || this.flying) return this.drawList(names);
    const key = names.join() + this.version, still = names.every((n) => app.state.drones.get(n).v < .5);
    // 떠 있는 드론은 바람에 흔들린다: 그보다 크게 움직였을 때만 다시 셈한다
    const moved = this.plan && names.some((n, i) => this.plan.from[i] && app.far(app.state.drones.get(n).p, this.plan.from[i]) > .6);
    if (names.length && this.film.length && (key !== this.key || (moved && still)) && performance.now() - (this.asked ?? -1e9) > 400) {
      this.key = key; this.asked = performance.now(); this.cursor = null;
      const scenes = this.film.map((one) => this.scene(one, names));
      const order = { id: app.id(), units: names, scenes, loop: this.loop, speed: this.speed };
      this.plan = { id: order.id, order, from: names.map((n) => app.state.drones.get(n).p), refused: scenes.some((s) => !s) ? t('swarm.draw.too_little') : '' };
      if (!this.plan.refused) app.tell('swarm/check', order);
    }
    if (!names.length || !this.film.length) this.plan = null, this.key = '';
    if (this.plan) this.plan.moved = moved;
    this.drawList(names);
  }
  heard(told) {  // swarm/preview. 두 조장이 답한다: 먼저 온 것
    if (!this.plan || told.id !== this.plan.id || this.plan.seen || this.plan.refused) return;
    if (told.refused) return void (this.plan.refused = String(told.refused));
    const { order } = this.plan;
    told.colors = told.legs.map((leg) => { const at = told.tracks[Math.min(told.tracks.length - 1, Math.ceil(leg.arrive / told.step))], s = order.scenes[leg.scene]; return order.units.map((_, i) => { let best = 0, d = 1e9; s.points.forEach((p, j) => { const e = this.app.far(p, [at[3 * i], at[3 * i + 1], at[3 * i + 2]]); if (e < d) d = e, best = j; }); return s.colors[best]; }); });
    told.near = Math.min(...told.nearest); told.fast = Math.max(...told.fastest);
    told.out = Math.max(...told.tracks.flatMap((row) => row.map((v, i) => (i % 3 === 2 ? v - CEILING : Math.abs(v) - FENCE))));
    this.plan.seen = told;
  }
  drawList(names) {
    const { app } = this, { drones } = app.state, seen = this.plan?.seen, bad = names.filter((n) => app.state.level(n, drones.get(n))), spare = app.alive().length;
    const wait = this.plan && !this.plan.refused ? '…' : '–', number = (level, text) => [seen ? level : 2, seen ? text : wait];
    const cells = names.map((n) => drones.get(n).battery), least = cells.length && !cells.includes(null) ? Math.min(...cells) : null, needs = .15 + (this.plan?.order.loop ? .15 : (seen?.duration ?? 0) / 600);  // 10 분에 다 쓴다고 넉넉히 보고 15 % 를 남긴다
    const rows = [
      [names.length && !bad.length ? 0 : 2, t('swarm.show.drones_ready'), `${names.length - bad.length} / ${names.length}`],
      [least === null ? 1 : least >= needs ? 0 : 2, t('swarm.show.battery', Math.ceil(needs * 100)), app.state.percent(least)],
      [spare > 1 ? 0 : spare ? 1 : 2, t('swarm.show.leaders_ready'), `${spare}`],
      [seen && !this.plan.moved ? 0 : 2, t('swarm.show.flown_by_sum'), this.plan?.refused ? '✕' : seen ? clock(seen.duration) : wait],
      [...number(seen?.near >= SAFE ? 0 : 2, `${seen?.near.toFixed(2)} m`)].toSpliced(1, 0, t('swarm.show.nearest', SAFE)),
      [...number(seen?.fast <= 3 ? 0 : 2, `${seen?.fast.toFixed(1)} m/s`)].toSpliced(1, 0, t('swarm.show.fastest', 3)),
      [...number(seen?.out <= 0 ? 0 : 2, seen?.out <= 0 ? '✓' : `+${seen?.out.toFixed(1)} m`)].toSpliced(1, 0, t('swarm.show.inside', FENCE, CEILING)),
    ];
    const key = JSON.stringify([rows, this.plan?.refused]);
    this.ready = rows.every((r) => r[0] < 2);
    this.go.disabled = !this.ready || !!this.flying;
    if (key === this.shown) return;
    this.shown = key;
    this.list.replaceChildren(...rows.map(([level, what, value]) => { const row = element('div'); row.dataset.level = level; row.append(element('i', '', ['✓', '!', '✕'][level]), element('span', '', what), element('b', 'sw-num', value)); return row; }));
    if (this.plan?.refused) { const row = element('div'); row.dataset.level = 2; row.append(element('i', '', '✕'), element('span', '', this.plan.refused)); this.list.append(row); }
  }
  launch() { if (this.ready && !this.flying) this.cursor = null, this.app.order(this.plan.order); }

  // ---- 시간표 ----
  buildTimeline() {
    const box = this.time = element('div', 'sw-time'), bar = element('div', 'bar'), lane = element('div', 'lane'), canvas = this.canvas = element('canvas');
    this.what = element('span', 'what sw-num');
    this.halt = button(t('swarm.show.pause'), () => { const f = this.flying; if (f) this.app.tell('swarm/order', { [f.paused ? 'resume' : 'pause']: f.id }); });
    this.play = button(t('swarm.show.play_ghost'), () => { this.playing = this.playing ? null : { when: performance.now(), from: this.cursor ?? 0 }; });
    bar.append(this.play, this.halt, this.what); lane.append(canvas); box.append(bar, lane);
    const scrub = (e) => { const r = canvas.getBoundingClientRect(), seen = this.plan?.seen; if (seen) this.playing = null, this.cursor = Math.max(0, Math.min(seen.duration, (e.clientX - r.left - 74) / (r.width - 84) * seen.duration)); };
    canvas.addEventListener('pointerdown', (e) => { canvas.setPointerCapture(e.pointerId); scrub(e); }); canvas.addEventListener('pointermove', (e) => { if (e.buttons & 1) scrub(e); });
    canvas.addEventListener('dblclick', () => { this.cursor = null; });
  }
  plans(list) { this.flying = (this.plan?.seen && list.find((p) => p.id === this.plan.id)) || null; if (!this.flying) return; this.playing = null; this.cursor = null; }
  reach() { const seen = this.plan?.seen; return seen ? seen.legs.flatMap((l) => this.plan.order.scenes[l.scene].points) : []; }
  // 지금 쇼의 어디인가 (s). 도는 쇼는 첫 장면으로 돌아온 다음부터 되풀이한다
  at() {
    const f = this.flying, seen = this.plan?.seen;
    if (!f || !seen) return null;
    const now = Math.max(0, Math.min(f.paused || Infinity, Date.now() / 1000) - f.start), first = seen.legs[0].leave, last = seen.legs.at(-1).leave;
    return now <= last ? now : this.loop ? first + (now - first) % (last - first) : last;
  }
  ghost(paths) {
    const seen = this.plan?.seen;
    if (this.playing && seen) { this.cursor = this.playing.from + (performance.now() - this.playing.when) / 1000; if (this.cursor >= seen.duration) this.playing = null, this.cursor = null; }
    if (!seen || this.cursor === null) return null;
    const k = Math.min(seen.tracks.length - 1.001, this.cursor / seen.step), a = seen.tracks[Math.floor(k)], b = seen.tracks[Math.floor(k) + 1], f = k % 1, n = this.plan.order.units.length, leg = Math.max(0, seen.legs.findLastIndex((l) => l.depart <= this.cursor));
    const point = (row, i) => [row[3 * i], row[3 * i + 1], row[3 * i + 2]], from = Math.max(0, Math.floor(seen.legs[leg].depart / seen.step)), to = Math.min(seen.tracks.length - 1, Math.ceil(seen.legs[leg].arrive / seen.step));
    return { points: Array.from({ length: n }, (_, i) => point(a, i).map((v, j) => v + (b[3 * i + j] - v) * f)), colors: seen.colors[leg], paths: paths && Array.from({ length: n }, (_, i) => [point(seen.tracks[from], i), point(seen.tracks[to], i)]) };
  }
  drawTimeline() {
    const { canvas } = this, r = canvas.parentElement.getBoundingClientRect(), ratio = Math.min(2, window.devicePixelRatio || 1), g = canvas.getContext('2d'), seen = this.plan?.seen, f = this.flying;
    if (!r.width) return;
    if (canvas.width !== Math.round(r.width * ratio) || canvas.height !== Math.round(r.height * ratio)) canvas.width = Math.round(r.width * ratio), canvas.height = Math.round(r.height * ratio);
    g.setTransform(ratio, 0, 0, ratio, 0, 0); g.clearRect(0, 0, r.width, r.height); g.font = '11px system-ui'; g.textBaseline = 'middle';
    this.halt.disabled = !f; say(this.halt, f?.waiting ? t('swarm.show.without') : f?.paused ? t('swarm.show.resume') : t('swarm.show.pause')); this.play.disabled = !seen || !!f; this.play.classList.toggle('on', !!this.playing);
    const live = this.at(), now = this.cursor ?? live;
    if (!seen) { this.what.textContent = tr('swarm.show.nothing_yet'); return; }
    const x = (s) => 74 + s / seen.duration * (r.width - 84), leg = seen.legs.findLastIndex((l) => l.depart <= (now ?? 0)), one = seen.legs[Math.max(0, leg)];
    const state = f ? (f.waiting ? tr('swarm.show.is_waiting') : f.paused ? tr('swarm.show.is_paused') : tr('swarm.show.is_flying')) : now !== null ? tr('swarm.show.is_ghost') : tr('swarm.show.is_ready');
    this.what.textContent = `${state} · ${clock(now ?? 0)} / ${clock(seen.duration)} · ${tr('swarm.show.scene', one.scene + 1, this.plan.order.scenes.length)} · ${(now ?? 0) < one.arrive ? tr('swarm.show.moving') : tr('swarm.show.holding')}`;
    this.strip.childNodes.forEach((row, i) => row.classList.toggle('now', now !== null && i === one.scene));
    // 장면
    g.fillStyle = '#8b9cb8'; g.fillText(tr('swarm.show.scenes'), 8, 24);
    for (const l of seen.legs) {
      g.fillStyle = '#16233a'; g.fillRect(x(l.depart), 6, x(l.arrive) - x(l.depart) - 1, 36);
      g.fillStyle = '#24528f'; g.fillRect(x(l.arrive), 6, Math.max(2, x(l.leave) - x(l.arrive) - 1), 36);
      const image = this.film[l.scene]?.image, wide = Math.min(52, x(l.leave) - x(l.depart) - 6);
      if (image && wide > 14) g.drawImage(image, x(l.arrive) - wide / 2, 8, wide, wide * H / W);
    }
    // 가까움 · 빠르기: 저마다의 줄에
    const chart = (y, high, values, top, limit, over, label, tint, unit) => {
      g.fillStyle = '#8b9cb8'; g.fillText(label, 8, y + 9);
      const k = Math.min(values.length - 1, Math.round((now ?? 0) / seen.step)), v = values[k], place = (value) => y + high - Math.min(1, value / top) * high;
      g.fillStyle = (over ? v > limit : v < limit) ? '#ff5c5c' : '#dce7f7'; g.fillText(`${v.toFixed(2)} ${unit}`, 8, y + 23);
      g.strokeStyle = '#22304a'; g.lineWidth = 1; g.beginPath(); g.moveTo(74, y + high); g.lineTo(r.width - 10, y + high); g.stroke();
      g.strokeStyle = '#ff5c5c'; g.setLineDash([4, 4]); g.beginPath(); g.moveTo(74, place(limit)); g.lineTo(r.width - 10, place(limit)); g.stroke(); g.setLineDash([]);
      g.strokeStyle = tint; g.lineWidth = 2; g.beginPath(); values.forEach((value, i) => { if (i * seen.step <= seen.duration) g.lineTo(x(i * seen.step), place(value)); }); g.stroke();
    };
    const each = Math.max(18, (r.height - 60) / 2);
    chart(48, each, seen.nearest, 1.2, SAFE, false, tr('swarm.show.gap'), '#5aa9ff', 'm');
    chart(54 + each, each, seen.fastest, 3.3, 3, true, tr('swarm.show.speed'), '#b48cff', 'm/s');
    if (now !== null) { g.strokeStyle = this.cursor !== null ? '#ffffff' : '#60ff96'; g.lineWidth = 2; g.beginPath(); g.moveTo(x(now), 2); g.lineTo(x(now), r.height - 2); g.stroke(); }
  }
}
