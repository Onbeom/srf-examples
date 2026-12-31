import type { Pose, Robot } from '../types.ts';

/** Where the robots have been */
export class Trails {
  private readonly trails = new Map<string, Pose[]>();  // App →

  follow(robots: Robot[]) {
    for (const { app, pose } of robots) {
      if (!pose) continue;
      const trail = this.trails.get(app) ?? [], last = trail.at(-1);
      const moved = last ? Math.hypot(pose.x - last.x, pose.y - last.y) : 1;
      if (moved > 1) trail.length = 0;  // it was put somewhere else
      if (moved > 0.03) trail.push(pose);
      if (trail.length > 300) trail.shift();
      this.trails.set(app, trail);
    }
  }

  of(app: string): Pose[] { return this.trails.get(app) ?? []; }
}
