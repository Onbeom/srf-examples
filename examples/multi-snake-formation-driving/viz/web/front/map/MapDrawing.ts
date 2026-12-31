import { tr } from 'srf-viz/i18n';
import { stateOf } from '../state.ts';
import { colorOf, type Costmap, type LabMap, type Picking, type Point, type Pose, type Robot, type Scan, type Status } from '../types.ts';
import type { MapView } from './MapView.ts';
import type { Trails } from './Trails.ts';

type Placed = Robot & { pose: Pose };
export interface Scene {
  map: LabMap; floor: HTMLCanvasElement; costmaps: Costmap[]; scans: Scan[]; status: Status | null;
  /** what is being picked now, and where */
  draft: { picking: NonNullable<Picking>; from: Point; heading?: number } | null;
}

/** Draws the common map, and over it the costmaps, the scans, the zones, the chargers and the robots */
export class MapDrawing {
  constructor(private readonly view: MapView, private readonly trails: Trails) {}

  draw(c: CanvasRenderingContext2D, { map, floor, costmaps, scans, status, draft }: Scene) {
    const placed = (status?.robots ?? []).filter((robot): robot is Placed => Boolean(robot.pose));  // where its tf says, as on the 2D map
    this.drawFloor(c, map, floor);
    this.drawCostmaps(c, costmaps);
    this.drawScans(c, scans);
    c.textAlign = 'center';
    c.textBaseline = 'middle';
    this.drawZones(c, map);
    this.drawChargers(c, status);
    c.lineJoin = 'round';
    this.drawTrails(c, placed);
    this.drawWays(c, placed);
    this.drawLine(c, placed);
    for (const robot of placed) this.drawLabel(c, robot.pose, colorOf(robot.number), [robot.name, tr(...stateOf(robot, status!))], (robot.number ?? 0) % 2 === 1);
    for (const robot of placed) this.drawRobot(c, robot.pose, colorOf(robot.number), robot.number ? String(robot.number) : '–');
    if (draft) this.drawDraft(c, draft);
  }

  private drawFloor(c: CanvasRenderingContext2D, map: LabMap, floor: HTMLCanvasElement) {
    const corner = this.view.toScreen(map.x, map.y + map.height * map.resolution), px = map.resolution * this.view.scale;
    c.imageSmoothingEnabled = false;
    c.drawImage(floor, corner.x, corner.y, map.width * px, map.height * px);
  }

  private drawCostmaps(c: CanvasRenderingContext2D, costmaps: Costmap[]) {
    for (const { image, corner: at, resolution, alpha } of costmaps) {
      const p = this.view.toScreen(at.x, at.y), cell = resolution * this.view.scale;
      c.save();
      c.globalAlpha = alpha;
      c.translate(p.x, p.y);
      c.rotate(-at.yaw);
      c.scale(cell, -cell);
      c.drawImage(image, 0, 0);
      c.restore();
    }
  }

  private drawScans(c: CanvasRenderingContext2D, scans: Scan[]) {
    for (const { points, color } of scans) {
      c.fillStyle = color;
      for (const point of points) { const p = this.view.toScreen(point.x, point.y); c.fillRect(p.x - 1.5, p.y - 1.5, 3, 3); }
    }
  }

  private drawZones(c: CanvasRenderingContext2D, map: LabMap) {
    for (const { kind, polygon } of map.zones) {
      if (kind === 'island') continue;
      c.beginPath();
      for (const [x, y] of polygon) { const p = this.view.toScreen(x, y); c.lineTo(p.x, p.y); }
      c.closePath();
      c.fillStyle = kind === 'start' ? 'rgba(90,169,255,.14)' : 'rgba(255,255,255,.07)';
      c.fill();
      c.strokeStyle = kind === 'start' ? 'rgba(90,169,255,.8)' : 'rgba(255,255,255,.18)';
      c.lineWidth = 1.5;
      c.setLineDash(kind === 'start' ? [7, 5] : []);
      c.stroke();
      c.setLineDash([]);
      if (kind !== 'start') continue;
      const left = Math.min(...polygon.map(([x]) => x)), top = Math.max(...polygon.map(([, y]) => y)), at = this.view.toScreen(left, top);
      c.fillStyle = '#8cc3ff';
      c.font = '600 13px system-ui';
      c.textAlign = 'left';
      c.fillText(tr('multi-snake-formation-driving.map.start_area'), at.x + 8, at.y + 24);
      c.textAlign = 'center';
    }
  }

  private drawChargers(c: CanvasRenderingContext2D, status: Status | null) {
    const size = Math.max(22, 0.5 * this.view.scale);
    for (const charger of status?.chargers ?? []) {
      const p = this.view.toScreen(charger.x, charger.y);
      c.fillStyle = charger.robot ? 'rgba(255,179,107,.28)' : 'rgba(84,209,140,.12)';
      c.strokeStyle = charger.robot ? '#ffb36b' : '#54d18c';
      c.lineWidth = 2;
      c.beginPath();
      c.roundRect(p.x - size / 2, p.y - size / 2, size, size, 5);
      c.fill();
      c.stroke();
      c.fillStyle = c.strokeStyle;
      c.font = '700 13px system-ui';
      c.fillText(`⚡${charger.name}`, p.x, p.y - size / 2 - 10);
    }
  }

  private drawTrails(c: CanvasRenderingContext2D, placed: Placed[]) {
    for (const robot of placed) {
      const trail = this.trails.of(robot.app);
      c.beginPath();
      for (const point of trail) { const p = this.view.toScreen(point.x, point.y); c.lineTo(p.x, p.y); }
      c.strokeStyle = colorOf(robot.number);
      c.globalAlpha = 0.35;
      c.lineWidth = 3;
      c.stroke();
      if (robot.home) {
        const p = this.view.toScreen(robot.home.x, robot.home.y);
        c.beginPath();
        c.arc(p.x, p.y, 0.2 * this.view.scale, 0, Math.PI * 2);
        c.globalAlpha = 0.8;
        c.lineWidth = 1.5;
        c.setLineDash([3, 3]);
        c.stroke();
        c.setLineDash([]);
      }
      c.globalAlpha = 1;
    }
  }

  /** where each robot goes and the way there */
  private drawWays(c: CanvasRenderingContext2D, placed: Placed[]) {
    for (const robot of placed) {
      const color = colorOf(robot.number), text = robot.number ? String(robot.number) : robot.name;
      if (robot.place && robot.heading !== undefined) this.drawHeading(c, this.view.toScreen(robot.place.x, robot.place.y), robot.heading, color);
      if (!robot.way?.length) {
        if (robot.place) this.drawFlag(c, this.view.toScreen(robot.place.x, robot.place.y), color, text);  // the way there is blocked
        continue;
      }
      const end = robot.way.at(-1)!, start = this.view.toScreen(robot.pose.x, robot.pose.y);
      for (const [style, wide] of [['#0c0f14', 7], [color, 4]] as const) {
        c.beginPath();
        c.moveTo(start.x, start.y);
        for (const [x, y] of robot.way) { const p = this.view.toScreen(x, y); c.lineTo(p.x, p.y); }
        c.strokeStyle = style;
        c.lineWidth = wide;
        c.stroke();
      }
      this.drawFlag(c, this.view.toScreen(end[0], end[1]), color, text);
    }
  }

  /** who follows whom */
  private drawLine(c: CanvasRenderingContext2D, placed: Placed[]) {
    for (const robot of placed) {
      const ahead = robot.number && placed.find((other) => other.number === robot.number! - 1);
      if (!ahead) continue;
      const from = this.view.toScreen(robot.pose.x, robot.pose.y), to = this.view.toScreen(ahead.pose.x, ahead.pose.y);
      c.beginPath();
      c.moveTo(from.x, from.y);
      c.lineTo(to.x, to.y);
      c.strokeStyle = 'rgba(215,224,236,.55)';
      c.lineWidth = 1.5;
      c.setLineDash([4, 4]);
      c.stroke();
      c.setLineDash([]);
    }
  }

  private drawDraft(c: CanvasRenderingContext2D, { picking: { robot, what }, from, heading }: NonNullable<Scene['draft']>) {
    if (what === 'pose') { this.drawRobot(c, { ...from, yaw: heading ?? 0 }, '#ffffff', String(robot.number || '–')); return; }
    const p = this.view.toScreen(from.x, from.y);
    if (heading !== undefined) this.drawHeading(c, p, heading, '#ffffff');
    this.drawFlag(c, p, '#ffffff', robot.number ? String(robot.number) : robot.name);
  }

  private drawHeading(c: CanvasRenderingContext2D, p: Point, yaw: number, color: string) {
    const tip = (angle: number, far: number) => [p.x + far * Math.cos(yaw + angle), p.y - far * Math.sin(yaw + angle)] as const;
    c.beginPath();
    c.moveTo(...tip(0, 34));
    c.lineTo(...tip(0.42, 20));
    c.lineTo(...tip(0, 23));
    c.lineTo(...tip(-0.42, 20));
    c.closePath();
    c.moveTo(p.x, p.y);
    c.lineTo(...tip(0, 24));
    c.lineWidth = 5;
    c.strokeStyle = '#0c0f14';
    c.stroke();
    c.lineWidth = 3;
    c.strokeStyle = c.fillStyle = color;
    c.stroke();
    c.fill();
  }

  private drawFlag(c: CanvasRenderingContext2D, p: Point, color: string, text: string) {
    c.font = '800 15px system-ui';
    const wide = c.measureText(text).width + 16;
    c.strokeStyle = '#0c0f14';
    c.lineWidth = 2;
    c.fillStyle = color;
    c.beginPath();
    c.arc(p.x, p.y, 6, 0, Math.PI * 2);
    c.rect(p.x - 1.5, p.y - 40, 3, 40);
    c.rect(p.x, p.y - 42, wide, 22);
    c.stroke();
    c.fill();
    c.fillStyle = '#0c0f14';
    c.fillText(text, p.x + wide / 2, p.y - 30);
  }

  private drawRobot(c: CanvasRenderingContext2D, { x, y, yaw }: Pose, color: string, number: string) {
    const p = this.view.toScreen(x, y), r = Math.max(11, 0.2 * this.view.scale);
    const tip = (angle: number, far: number) => [p.x + far * Math.cos(yaw + angle), p.y - far * Math.sin(yaw + angle)] as const;
    c.beginPath();
    c.moveTo(...tip(0, r * 1.75));
    c.lineTo(...tip(0.62, r));
    c.lineTo(...tip(-0.62, r));
    c.closePath();
    c.fillStyle = color;
    c.fill();
    c.beginPath();
    c.arc(p.x, p.y, r, 0, Math.PI * 2);
    c.fill();
    c.lineWidth = 2;
    c.strokeStyle = '#0c0f14';
    c.stroke();
    c.fillStyle = '#0c0f14';
    c.font = `800 ${Math.round(r * 1.1)}px system-ui`;
    c.fillText(number, p.x, p.y + 1);
  }

  /** Beside the way the robot drives, and neighbours in the line on opposite sides, so that the labels do not cover the line */
  private drawLabel(c: CanvasRenderingContext2D, { x, y, yaw }: Pose, color: string, lines: string[], first: boolean) {
    const p = this.view.toScreen(x, y), far = Math.max(11, 0.2 * this.view.scale) + 8, side = first ? -1 : 1;
    c.font = '700 12px system-ui';
    const wide = Math.max(...lines.map((line) => c.measureText(line).width)) + 12, high = 16 * lines.length + 4;
    const upright = Math.abs(Math.sin(yaw)) > 0.7;
    const at = upright ? { x: p.x + side * (far + wide / 2), y: p.y } : { x: p.x, y: p.y + side * (far + high / 2) };
    c.fillStyle = 'rgba(12,15,20,.82)';
    c.beginPath();
    c.roundRect(at.x - wide / 2, at.y - high / 2, wide, high, 5);
    c.fill();
    lines.forEach((line, i) => {
      c.fillStyle = i ? color : '#d7e0ec';
      c.fillText(line, at.x, at.y - high / 2 + 10 + 16 * i);
    });
  }
}
