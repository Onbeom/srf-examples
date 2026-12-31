import { t } from 'srf-viz/i18n';
import defineConsole, { type SwarmConsole } from './SwarmConsole.ts';
import type { SwarmHost } from './SwarmHost.ts';

/** The tab "Swarm": the console of the flock, the first thing that is seen (viz/web/main.cpp) */
export class SwarmPlugin implements SrfViz.PluginDefinition {
  readonly main: SrfViz.PluginMain;

  constructor(private readonly host: SwarmHost) {
    const { window } = host, page = Object.assign(window.document.createElement(defineConsole(window)) as SwarmConsole, { host });
    this.main = { title: t('swarm.main.swarm'), apps: 'none', closable: false, factory: page, connected: () => page.show(true), disconnected: () => page.show(false) };
  }

  placed() { this.host.view('swarm')!.activate(); }
}
