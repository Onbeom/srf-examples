import defineVla, { type Vla } from './Vla.ts';
import type { VlaHost } from './VlaRows.ts';

/** VLA 패널: 어느 서버가 집는지, 그 모델, vla_pilot 이 알리는 것 */
export class VlaPlugin implements SrfViz.PluginDefinition {
  readonly menu: SrfViz.PluginMenu<Vla>;

  constructor(host: VlaHost) {
    const panel = Object.assign(host.window.document.createElement(defineVla(host.window)) as Vla, { host });
    this.menu = { title: 'VLA', factory: panel };
    host.subscribe('vla_pilot/status', ({ data }) => panel.hear(data));
  }
}
