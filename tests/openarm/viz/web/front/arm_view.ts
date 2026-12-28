// The OpenArm tab: both arms, and at the TCP of each a handle to drag, like the interactive marker of RViz. The see-through arm is where the joints would go; letting go plans the way there, and the bar below plays it and sends the arm (PlanBar.ts)
import { t, tr } from 'srf-viz/i18n';
import { drawParts } from 'srf-viz/mesh3d';
import type { Arms, Plan } from './Arms.ts';
import definePlanBar, { PLANNERS, type PlanBar, type Way } from './PlanBar.ts';
import { solve, type Forward, type Limit, type Matrix } from './ik.ts';

type Point = readonly number[];
type Projected = { x: number; y: number; depth: number };
type Part = { kind: 'free' } | { kind: 'along' | 'around'; axis: number };
interface Joint { name: string; child: string; axis: number[]; limit: Limit }
/** one arm. target: where its handle is being dragged, null = nobody holds it · goal: the joints that bring it there */
interface Side { side: string; tip: string; joints: Joint[]; target: Matrix | null; goal: { q: number[]; reached: boolean } | null }

/** what the bar shows. path: the way of the TCP */
interface Planned { side: Side; phase: 'planning' | 'ready' | 'going' | 'failed'; text: SrfViz.Said; plan: Plan | null; path: Point[]; time: number; playing: boolean }

const COLORS = ['#ff6b6b', '#54d18c', '#6aa9ff'];
const ARROW_M = 0.14, RING_M = 0.09;
const HIT_PX = 12, BALL_PX = 13;
const add = (a: Point, b: Point, by = 1) => a.map((value, i) => value + b[i] * by);
const dot = (a: Point, b: Point) => a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
const place = (pose: Matrix) => [pose[0][3], pose[1][3], pose[2][3]];
const column = (pose: Matrix, i: number) => [pose[0][i], pose[1][i], pose[2][i]];
const moved = (pose: Matrix, by: Point): Matrix => pose.map((row, i) => (i < 3 ? [row[0], row[1], row[2], row[3] + by[i]] : [...row]));

/** turned about one of its own axes, where it is */
function turned(pose: Matrix, axis: number, angle: number): Matrix {
  const c = Math.cos(angle), s = Math.sin(angle), i = (axis + 1) % 3, j = (axis + 2) % 3;
  return pose.map((row) => {
    const next = [...row];
    [next[i], next[j]] = [row[i] * c + row[j] * s, row[j] * c - row[i] * s];
    return next;
  });
}

/** the arms of the URDF: the seven turning joints of a side, and the link of its TCP */
function sidesOf(urdf: string): Side[] {
  const joints = [...new DOMParser().parseFromString(urdf, 'text/xml').querySelectorAll('robot > joint')];
  return ['left', 'right'].flatMap((side) => {
    const tip = joints.map((joint) => joint.querySelector('child')!.getAttribute('link')!).find((link) => link.includes(side) && link.endsWith('_tcp'));
    const chain = joints.filter((joint) => joint.getAttribute('type') === 'revolute' && joint.getAttribute('name')!.includes(`_${side}_joint`)).map((joint) => ({
      name: joint.getAttribute('name')!, child: joint.querySelector('child')!.getAttribute('link')!,
      axis: (joint.querySelector('axis')?.getAttribute('xyz') ?? '1 0 0').trim().split(/\s+/).map(Number),
      limit: { lower: Number(joint.querySelector('limit')?.getAttribute('lower')), upper: Number(joint.querySelector('limit')?.getAttribute('upper')) },
    }));
    return tip && chain.length ? [{ side, tip, joints: chain, target: null, goal: null }] : [];
  });
}

export type ArmViewHost = {
  latest(name: 'joint_states'): SrfViz.Messages[7] | undefined;
  latest(name: 'robot_description'): { data: string } | undefined;
} & SrfViz.Host;

export function armView(host: ArmViewHost, arms: Arms) {
  const view = host.addView({ id: 'openarm', title: 'OpenArm' });
  const canvas = document.createElement('canvas');
  Object.assign(canvas.style, { width: '100%', height: '100%', display: 'block', touchAction: 'none' });
  const bar = document.createElement(definePlanBar(window)) as PlanBar;
  view.panel.append(canvas, bar);
  const WAY = 'openarm.way', kept = host.router.getSearchParams().get(WAY);
  let way: Way = kept === 'joint' ? kept : 'straight', planned: Planned | null = null, drawnAt = 0;
  bar.way = way;
  const context = canvas.getContext('2d')!;
  const camera = { yaw: 1.15, pitch: 1.1, distance: 1.2, tx: 0.1, ty: 0, tz: 0.42 };  // from the front, a little above
  let sides: Side[] = [], urdf = '', note = '', noteUntil = 0;
  let drag: { pointer: number; side: Side | null; part: Part | null; pan: boolean; x: number; y: number } | null = null, over: { side: Side; part: Part } | null = null;

  const now = () => {
    const state = host.latest('joint_states');
    return new Map((state?.names ?? []).map((name, i) => [name, state!.positions[i]]));
  };
  const posed = (side: Side, q: readonly number[]) => new Map([...now(), ...side.joints.map(({ name }, i) => [name, q[i]] as const)]);

  function project(point: Point): Projected | null {
    const width = canvas.clientWidth, height = canvas.clientHeight, dx = point[0] - camera.tx, dy = point[1] - camera.ty, dz = point[2] - camera.tz;
    const cy = Math.cos(camera.yaw), sy = Math.sin(camera.yaw), cp = Math.cos(camera.pitch), sp = Math.sin(camera.pitch), ry = cy * dy - sy * dx;
    const depth = ry * sp - dz * cp + camera.distance;
    if (depth <= 0.05) return null;
    const scale = Math.min(width, height) * 0.95 / depth;  // as the 3D view and srf-viz/mesh3d
    return { x: width / 2 + (cy * dx + sy * dy) * scale, y: height * 0.56 - (ry * cp + dz * sp) * scale, depth };
  }
  /** what is right, up and away on the screen, in the frame of the robot */
  const screenAxes = () => {
    const cy = Math.cos(camera.yaw), sy = Math.sin(camera.yaw), cp = Math.cos(camera.pitch), sp = Math.sin(camera.pitch);
    return { right: [cy, sy, 0], up: [-sy * cp, cy * cp, sp], away: [-sy * sp, cy * sp, -cp] };
  };
  const metresPerPixel = (depth: number) => depth / (Math.min(canvas.clientWidth, canvas.clientHeight) * 0.95);

  /** where the arm is on its way to, by the panel: also what a slider or an earlier drop asked for. null = it stands */
  const aimOf = (side: Side): number[] | null => {
    const q = side.joints.map(({ name }) => arms.goal(name));
    return q.every((value) => value !== undefined) ? q as number[] : null;
  };
  const handleOf = (side: Side): Matrix | null => {
    const aim = aimOf(side);
    return side.target ?? (aim ? host.urdfTransforms(posed(side, aim)) : host.urdfTransforms())?.get(side.tip) ?? null;
  };
  const arrow = (pose: Matrix, axis: number) => [0, 1].map((k) => project(add(place(pose), [0, 1, 2].map((i) => (i === axis ? 1 : 0)), k ? ARROW_M : 0.03)));  // along the axes of the robot
  const ring = (pose: Matrix, axis: number) => Array.from({ length: 41 }, (_, i) => {
    const angle = i / 40 * 2 * Math.PI, u = column(pose, (axis + 1) % 3), v = column(pose, (axis + 2) % 3);
    return project(add(add(place(pose), u, RING_M * Math.cos(angle)), v, RING_M * Math.sin(angle)));
  });

  const toSegment = (x: number, y: number, a: Projected, b: Projected) => {
    const dx = b.x - a.x, dy = b.y - a.y, k = Math.max(0, Math.min(1, ((x - a.x) * dx + (y - a.y) * dy) / (dx * dx + dy * dy || 1)));
    return Math.hypot(x - a.x - k * dx, y - a.y - k * dy);
  };
  /** what is under the pointer: a ball first (of two the one in front), then the nearest arrow or ring */
  function pick(x: number, y: number): { side: Side; part: Part } | null {
    const balls = sides.flatMap((side) => {
      const pose = handleOf(side), at = pose && project(place(pose));
      return at && Math.hypot(x - at.x, y - at.y) <= BALL_PX ? [{ side, depth: at.depth }] : [];
    }).sort((a, b) => a.depth - b.depth);
    if (balls.length) return { side: balls[0].side, part: { kind: 'free' } };
    let best: { side: Side; part: Part } | null = null, near = HIT_PX;
    for (const side of sides) {
      const pose = handleOf(side), at = pose && project(place(pose));
      if (!pose || !at) continue;
      for (const axis of [0, 1, 2]) {
        const [a, b] = arrow(pose, axis);
        if (a && b && toSegment(x, y, a, b) < near) near = toSegment(x, y, a, b), best = { side, part: { kind: 'along', axis } };
        const points = ring(pose, axis);
        for (let i = 1; i < points.length; ++i) {
          const [from, to] = [points[i - 1], points[i]];
          if (from && to && toSegment(x, y, from, to) < near) near = toSegment(x, y, from, to), best = { side, part: { kind: 'around', axis } };
        }
      }
    }
    return best;
  }

  function solveFor(side: Side) {
    const forward: Forward = (q) => {
      const links = host.urdfTransforms(posed(side, q))!;
      return { tip: links.get(side.tip)!, joints: side.joints.map(({ child, axis }) => {
        const link = links.get(child)!, length = Math.hypot(...axis);
        return { point: place(link), axis: [0, 1, 2].map((r) => dot(link[r], axis) / length) };
      }) };
    };
    const at = now(), start = side.goal?.reached ? side.goal.q : aimOf(side) ?? side.joints.map(({ name }) => at.get(name) ?? 0);
    side.goal = solve(forward, start, side.joints.map(({ limit }) => limit), side.target!);
  }

  function dragTo(x: number, y: number) {
    const { side, part } = drag!, pose = handleOf(side!)!, at = project(place(pose));
    if (!at || !part) return;
    const dx = x - drag!.x, dy = y - drag!.y;
    if (part.kind === 'free') {
      const { right, up } = screenAxes(), size = metresPerPixel(at.depth);
      side!.target = moved(pose, add(right.map((value) => value * dx * size), up, -dy * size));
    } else if (part.kind === 'along') {
      const axis = [0, 1, 2].map((i) => (i === part.axis ? 1 : 0)), end = project(add(place(pose), axis, 0.05));
      if (!end) return;
      const sx = (end.x - at.x) / 0.05, sy = (end.y - at.y) / 0.05, size = sx * sx + sy * sy;
      if (size * metresPerPixel(at.depth) ** 2 < 0.02) return;  // the arrow points at the eye: the pointer says nothing about it
      side!.target = moved(pose, axis.map((value) => value * (dx * sx + dy * sy) / size));
    } else {
      let angle = Math.atan2(y - at.y, x - at.x) - Math.atan2(drag!.y - at.y, drag!.x - at.x);
      angle = Math.atan2(Math.sin(angle), Math.cos(angle));
      side!.target = turned(pose, part.axis, dot(column(pose, part.axis), screenAxes().away) > 0 ? angle : -angle);
    }
    solveFor(side!);
  }

  const say = (text: string) => { note = text; noteUntil = performance.now() + 4000; };
  const letGo = () => { for (const side of sides) side.target = side.goal = null; planned = null; };
  function drop(side: Side) {
    if (!side.target || !side.goal) return;
    if (side.goal.reached && !aimOf(side)) return void ask(side);
    say(tr(side.goal.reached ? 'openarm.still_moving' : 'openarm.out_of_reach'));
    letGo();
  }

  /** a trajectory to where the handle was let go, played once when it comes */
  async function ask(side: Side) {
    const mine: Planned = planned = { side, phase: 'planning', text: t('openarm.planning'), plan: null, path: [], time: 0, playing: true };
    try {
      const plan = await arms.plan(new Map(side.joints.map(({ name }, i) => [name, side.goal!.q[i]])), PLANNERS[way]);
      if (planned !== mine) return;
      const every = Math.ceil(plan.points.length / 40);  // enough for a smooth line
      const shown = plan.points.filter((_, i) => i % every === 0 || i === plan.points.length - 1);
      mine.path = shown.map((q) => place(host.urdfTransforms(new Map(plan.joints.map((name, i) => [name, q[i]])))!.get(side.tip)!));
      Object.assign(mine, { plan, phase: 'ready', text: plan.straight ? t('openarm.planned_straight') : way === 'straight' ? t('openarm.planned_instead') : t('openarm.planned_joint') });
    } catch (error) {
      if (planned === mine) Object.assign(mine, { phase: 'failed', text: t('openarm.no_plan', (error as Error).message) });
    }
  }
  bar.onWay = (chosen) => {
    way = chosen;
    host.router.replaceUpsertSearchParam({ [WAY]: way === 'straight' ? [] : [way] });
    if (planned && planned.phase !== 'going') void ask(planned.side);
  };
  bar.onPlay = () => {
    if (!planned?.plan) return;
    if (!planned.playing && planned.time >= planned.plan.seconds) planned.time = 0;
    planned.playing = !planned.playing;
  };
  bar.onSeek = (time) => { if (planned?.phase === 'ready') planned.time = time, planned.playing = false; };
  bar.onCancel = () => { if (planned?.phase === 'going') void arms.halt(); letGo(); };
  bar.onExecute = async () => {
    const mine = planned;
    if (!mine?.plan || mine.phase !== 'ready') return;
    mine.playing = false;
    const problem = await arms.execute(mine.plan);
    if (planned !== mine) return void (problem || arms.halt());  // canceled while the answer was on its way
    if (problem) mine.text = problem;
    else mine.phase = 'going', mine.text = t('openarm.going'), mine.side.target = mine.side.goal = null;
  };

  /** the joints of a plan at a time, straight between its points as the controller goes */
  function poseAt({ times, points, seconds }: Plan, time: number) {
    if (time >= seconds) return points.at(-1)!;
    const i = Math.max(1, times.findIndex((at) => at > time)), k = (time - times[i - 1]) / (times[i] - times[i - 1]);
    return points[i].map((value, j) => points[i - 1][j] + (value - points[i - 1][j]) * k);
  }

  function step(now: number) {
    const passed = (now - drawnAt) / 1000;
    drawnAt = now;
    if (!planned) return bar.show(null);
    const { plan, side } = planned, seconds = plan?.seconds ?? 0;
    if (plan && planned.phase === 'going') {
      const gone = arms.going(plan);
      if (gone === undefined) return planned = null, bar.show(null);
      planned.time = Math.min(seconds, gone);
    } else if (plan && planned.playing) {
      planned.time = Math.min(seconds, planned.time + passed);
      planned.playing = planned.time < seconds;
    }
    bar.show({ side: side.side, phase: planned.phase, text: planned.text, time: planned.time, seconds, playing: planned.playing });
  }

  const inside = (event: PointerEvent) => {
    const rect = canvas.getBoundingClientRect();
    return [event.clientX - rect.left, event.clientY - rect.top] as const;
  };
  canvas.addEventListener('contextmenu', (event) => event.preventDefault());
  canvas.addEventListener('pointerdown', (event) => {
    if (drag) return;
    const [x, y] = inside(event), hit = event.button === 0 ? pick(x, y) : null;
    if (hit) {  // a new pose: what was planned is over
      for (const side of sides) if (side !== hit.side) side.target = side.goal = null;
      planned = null;
    }
    drag = { pointer: event.pointerId, side: hit?.side ?? null, part: hit?.part ?? null, pan: event.button === 2 || event.shiftKey, x, y };
    canvas.setPointerCapture(event.pointerId);
    event.preventDefault();
  });
  canvas.addEventListener('pointermove', (event) => {
    const [x, y] = inside(event);
    if (drag && drag.pointer !== event.pointerId) return;  // a second finger
    if (!drag) {
      over = pick(x, y);
      canvas.style.cursor = over ? 'grab' : 'default';
      return;
    }
    if (drag.side) dragTo(x, y);
    else if (drag.pan) {
      const { right, up } = screenAxes(), size = metresPerPixel(camera.distance);
      [camera.tx, camera.ty, camera.tz] = add(add([camera.tx, camera.ty, camera.tz], right, -(x - drag.x) * size), up, (y - drag.y) * size);
    } else {
      camera.yaw -= (x - drag.x) * 0.008;
      camera.pitch = Math.max(0.12, Math.min(1.55, camera.pitch - (y - drag.y) * 0.008));
    }
    [drag.x, drag.y] = [x, y];
  });
  canvas.addEventListener('pointerup', (event) => {
    if (drag?.pointer !== event.pointerId) return;
    const side = drag.side;
    drag = null;
    if (side) drop(side);
  });
  canvas.addEventListener('pointercancel', (event) => {
    if (drag?.pointer !== event.pointerId) return;
    if (drag.side) letGo();
    drag = null;
  });
  canvas.addEventListener('wheel', (event) => {
    event.preventDefault();
    camera.distance = Math.max(0.35, Math.min(5, camera.distance * (event.deltaY < 0 ? 0.9 : 1.1)));
  }, { passive: false });

  const line = (points: (Projected | null)[], color: string, width: number) => {
    context.strokeStyle = color, context.lineWidth = width;
    context.beginPath();
    for (const point of points) if (point) context.lineTo(point.x, point.y);
    context.stroke();
  };

  function drawHandle(side: Side) {
    const pose = handleOf(side), at = pose && project(place(pose));
    if (!pose || !at) return;
    const held = drag?.side === side ? drag.part : over?.side === side && !drag ? over.part : null;
    const lit = (kind: Part['kind'], axis = -1) => held?.kind === kind && (held.kind === 'free' || held.axis === axis);
    for (const axis of [0, 1, 2]) {
      line(ring(pose, axis), COLORS[axis], lit('around', axis) ? 5 : 2);
      const [a, b] = arrow(pose, axis);
      if (!a || !b) continue;
      line([a, b], COLORS[axis], lit('along', axis) ? 6 : 3);
      const angle = Math.atan2(b.y - a.y, b.x - a.x);
      context.fillStyle = COLORS[axis];
      context.beginPath();
      for (const [forth, across] of [[9, 0], [-5, 7], [-5, -7]]) context.lineTo(b.x + forth * Math.cos(angle) - across * Math.sin(angle), b.y + forth * Math.sin(angle) + across * Math.cos(angle));
      context.fill();
    }
    context.beginPath();
    context.arc(at.x, at.y, lit('free') ? BALL_PX : BALL_PX - 3, 0, 2 * Math.PI);
    context.fillStyle = side.goal && !side.goal.reached ? '#ff6b6b' : '#ffdc5a';
    context.fill();
    context.font = '600 12px system-ui';
    context.lineWidth = 3, context.strokeStyle = '#000b', context.fillStyle = '#ffe178';
    const label = tr(`openarm.${side.side}`);
    context.strokeText(label, at.x + 16, at.y - 14), context.fillText(label, at.x + 16, at.y - 14);
  }

  function draw() {
    requestAnimationFrame(draw);
    step(performance.now());
    const width = canvas.clientWidth, height = canvas.clientHeight, ratio = window.devicePixelRatio || 1;
    if (!width || !height) return;
    if (canvas.width !== Math.floor(width * ratio) || canvas.height !== Math.floor(height * ratio)) [canvas.width, canvas.height] = [Math.floor(width * ratio), Math.floor(height * ratio)];
    context.setTransform(ratio, 0, 0, ratio, 0, 0);
    context.clearRect(0, 0, width, height);
    const text = host.latest('robot_description')?.data ?? '';
    if (text !== urdf) urdf = text, sides = text ? sidesOf(text) : [], drag = over = planned = null;
    for (let i = -4; i <= 4; ++i) for (const [a, b] of [[[i / 4, -1, 0], [i / 4, 1, 0]], [[-1, i / 4, 0], [1, i / 4, 0]]]) line([project(a), project(b)], '#1a2431', 1);

    const info = { camera, width, height };
    drawParts(context, host.urdfVisuals(), info);
    const links = host.urdfTransforms();
    for (const side of sides) {
      const aim = aimOf(side), shown = planned?.side === side && planned.phase === 'ready' && planned.plan;
      const goal = shown ? { q: side.joints.map(({ name }) => poseAt(shown, planned!.time)[shown.joints.indexOf(name)]), reached: true } : side.goal ?? (aim && { q: aim, reached: true });
      if (!goal || !links) continue;
      const ghost = [...host.urdfTransforms(posed(side, goal.q))!].filter(([name, pose]) => pose.some((row, r) => row.some((value, c) => Math.abs(value - links.get(name)![r][c]) > 0.002)));
      drawParts(context, host.urdfVisuals(new Map(ghost)), info, { color: goal.reached ? [106, 169, 255] : [255, 107, 107], alpha: 0.4 });
    }
    if (planned?.path.length) {
      const path = planned.path.map(project);
      line(path, '#ffdc5a', 3);
      context.fillStyle = '#ffdc5a';
      for (const at of path) if (at) context.beginPath(), context.arc(at.x, at.y, 2.5, 0, 2 * Math.PI), context.fill();
    }
    for (const side of sides) drawHandle(side);

    context.font = '12px system-ui';
    context.fillStyle = '#8fa3bd';
    context.fillText(tr('openarm.how_to_drag'), 12, height - 12);
    if (performance.now() < noteUntil) context.fillStyle = '#ffb36b', context.font = '600 14px system-ui', context.fillText(note, 12, 24);
  }
  requestAnimationFrame(draw);
  window.addEventListener('app-reference', () => { letGo(); drag = null; });
}
