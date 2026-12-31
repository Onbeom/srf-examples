import type { FormationHost } from '../FormationHost.ts';
import type { Costmap } from '../types.ts';
import type { Frames } from './Frames.ts';

/** how much of them is seen */
const ALPHA = { global_costmap: 0.55, local_costmap: 0.6 } as const;

/** The last costmaps of every robot */
export class Costmaps {
  static readonly NAMES = Object.keys(ALPHA);
  private readonly grids = new Map<string, SrfViz.Grid>();  // "<costmap> <origin>"

  constructor(private readonly host: FormationHost, private readonly frames: Frames) {
    for (const name of Costmaps.NAMES) host.subscribe(`${name}/costmap`, (grid, origin) => { this.grids.set(`${name} ${origin}`, grid); }, { allOrigins: true });
  }

  /** seen: the Apps whose costmap is drawn */
  of(seen: (name: string) => string[]): Costmap[] {
    const { host, frames, grids } = this;
    const paint = (host.plugin('navigation')?.api as { costmapCanvas(grid: SrfViz.Grid): HTMLCanvasElement | null } | undefined)?.costmapCanvas;
    return Object.entries(ALPHA).flatMap(([name, alpha]) => seen(name).flatMap((origin) => {
      const grid = grids.get(`${name} ${origin}`), frame = grid && frames.inMap(origin, grid.header.frame), image = grid && paint?.(grid);
      if (!image || !frame) return [];
      return [{ image, alpha, resolution: grid.resolution, corner: { ...host.transformPoint(frame, grid.origin.position.x, grid.origin.position.y), yaw: frame.yaw + host.yawOf(grid.origin.orientation) } }];
    }));
  }
}
