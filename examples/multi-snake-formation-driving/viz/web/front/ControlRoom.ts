import type { FormationHost } from './FormationHost.ts';
import type { LabMap, Reply, Status } from './types.ts';

/** The control room of the mission (viz/nodes/control_room_node.cpp): what it says, five times a second, and what it is told to do */
export class ControlRoom {
  private hasMap = false;

  constructor(private readonly host: FormationHost, private readonly heard: { map(map: LabMap): void; status(status: Status): void }) {}

  /** also while nothing is shown: the map draws where the robots have been */
  listen() {
    this.refresh();
    this.host.window.setInterval(() => this.refresh(), 200);
  }

  tell(method: string, params: object = {}): Promise<Reply> { return this.host.callService(`formation/${method}`, params, { timeoutMs: 15000 }); }

  private async refresh() {
    try {
      if (!this.hasMap) { this.heard.map(await this.host.callService('formation/map', {})); this.hasMap = true; }
      this.heard.status(await this.host.callService('formation/status', {}));
    } catch { /* the viewer is connecting again */ }
  }
}
