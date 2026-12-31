import { t } from 'srf-viz/i18n';
import { ControlRoom } from './ControlRoom.ts';
import type { FormationHost } from './FormationHost.ts';
import { Costmaps } from './layers/Costmaps.ts';
import defineLayers, { type FormationLayers } from './layers/FormationLayers.ts';
import { Frames } from './layers/Frames.ts';
import { LayerChoice } from './layers/LayerChoice.ts';
import { Scans } from './layers/Scans.ts';
import defineMap, { type FormationMap } from './map/FormationMap.ts';
import definePanel, { type FormationPanel } from './panel/FormationPanel.ts';
import type { Picking, Status } from './types.ts';

/** The mission: the main tab with the map, and the tab on the right with the buttons and the robots */
export class FormationPlugin implements SrfViz.PluginDefinition {
  private readonly map: FormationMap;
  private readonly layers: FormationLayers;
  private readonly panel: FormationPanel;
  private readonly choice: LayerChoice;
  private readonly costmaps: Costmaps;
  private readonly scans: Scans;
  private status: Status | null = null;
  private mapShown = false;
  private panelShown = false;
  readonly main: SrfViz.PluginMain;
  readonly menu: SrfViz.PluginMenu;

  constructor(private readonly host: FormationHost) {
    const { window } = host, { document } = window, frames = new Frames(host);
    const map = this.map = document.createElement(defineMap(window)) as FormationMap;
    const layers = this.layers = document.createElement(defineLayers(window)) as FormationLayers;
    const panel = this.panel = document.createElement(definePanel(window)) as FormationPanel;
    const choice = this.choice = new LayerChoice(host);
    this.costmaps = new Costmaps(host, frames);
    this.scans = new Scans(host, frames);
    this.main = {
      title: t('multi-snake-formation-driving.web.formation'), apps: 'none', closable: false,
      factory: () => { const both = document.createElement('div'); both.append(map, layers); return both; },
      connected: () => { this.mapShown = true; this.drawSeen(); },
      disconnected: () => { this.mapShown = false; },
    };
    this.menu = {
      title: t('multi-snake-formation-driving.web.mission'), allApps: true, factory: panel,
      connected: () => { this.panelShown = true; if (this.status) panel.show(this.status); },
      disconnected: () => { this.panelShown = false; },
    };
    Object.assign(layers, { layers: choice.titles, on: choice.on, changed: () => { choice.keep(); this.drawSeen(); } });
    const room = new ControlRoom(host, { map: (lab) => map.setMap(lab), status: (status) => this.show(status) });
    panel.call = (method, params) => room.tell(method, params);
    panel.pick = (what) => { this.pick(what); if (what) host.view('formation')?.activate(); };
    map.picked = (what, { x, y }, heading) => {
      this.pick(null);
      if (what.what === 'place') panel.ask('go_to', { app: what.robot.app, x, y, heading });
      else panel.ask('initial_pose', { app: what.robot.app, x, y, yaw: heading ?? 0 });
    };
    room.listen();
  }

  private pick(what: Picking) {
    this.map.pick(what);
    this.panel.showPicking(what);
  }

  private show(status: Status) {
    const { map, layers, panel, choice } = this;
    this.status = status;
    map.show(status);
    choice.follow(status.robots);
    layers.show(choice.robots, choice.colors);
    this.drawSeen();
    if (this.panelShown) panel.show(status);
  }

  private drawSeen() {
    const { map, choice, costmaps, scans } = this;
    if (this.mapShown) map.showSeen(costmaps.of((layer) => choice.seen(layer)), choice.seen('scan').map((origin) => ({ points: scans.of(origin), color: choice.colorOf(origin) })));
  }
}
