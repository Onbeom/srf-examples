import type { LabMap, Point } from '../types.ts';

/** What of the map the screen shows. Of the screen it only needs how large it is */
export class MapView {
  /** px per m */
  scale = 0;
  private x = 0;  // the middle of the screen in the map
  private y = 0;

  constructor(private readonly screen: { readonly clientWidth: number; readonly clientHeight: number }) {}

  toMap({ x, y }: Point): Point { return { x: this.x + (x - this.screen.clientWidth / 2) / this.scale, y: this.y - (y - this.screen.clientHeight / 2) / this.scale }; }
  toScreen(x: number, y: number): Point { return { x: this.screen.clientWidth / 2 + (x - this.x) * this.scale, y: this.screen.clientHeight / 2 - (y - this.y) * this.scale }; }

  /** at: the place on the screen that stays where it is */
  zoom(at: Point, factor: number) {
    const fixed = this.toMap(at);
    this.scale = Math.min(400, Math.max(10, this.scale * factor));
    const now = this.toMap(at);
    this.x += fixed.x - now.x;
    this.y += fixed.y - now.y;
  }

  /** px */
  drag(dx: number, dy: number) {
    this.x -= dx / this.scale;
    this.y += dy / this.scale;
  }

  fit(map: LabMap) {
    const width = map.width * map.resolution, height = map.height * map.resolution;
    this.x = map.x + width / 2;
    this.y = map.y + height / 2;
    this.scale = Math.min(this.screen.clientWidth / width, this.screen.clientHeight / height) * 0.97;
  }
}
