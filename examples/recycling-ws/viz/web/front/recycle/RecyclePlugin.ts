import { t } from 'srf-viz/i18n';
import { GraspTarget } from './GraspTarget.ts';
import defineRecycle, { type Recycle } from './Recycle.ts';
import type { RecycleHost } from './RecycleHost.ts';
import { RecycleMission } from './RecycleMission.ts';

/** 분리수거 패널: 시작 · 중지와 미션 정책, 3D 화면의 집을 물체 */
export class RecyclePlugin implements SrfViz.PluginDefinition {
  private readonly panel: Recycle;
  private known = false;
  readonly menu: SrfViz.PluginMenu<Recycle>;
  readonly overlays: SrfViz.Overlay[];

  constructor(private readonly host: RecycleHost) {
    const { window } = host, panel = this.panel = window.document.createElement(defineRecycle(window)) as Recycle;
    Object.assign(panel, { host, mission: new RecycleMission(host, (text, level) => panel.tell(text, level)) });
    this.overlays = [new GraspTarget(host)];
    this.menu = { title: t('recycling-ws.recycle.recycling'), factory: panel };
    window.setInterval(() => { if (!this.known) this.loadPolicies(); }, 3000);
    this.loadPolicies();
    host.subscribe('vla_pilot/status', ({ data }) => panel.hearVla(data));
    host.subscribe('recycle/status', ({ data }) => {
      try { panel.showStatus(JSON.parse(data)); } catch { /* not JSON */ }
    });
  }

  // artifacts/srf_recycling_ws/configs/policy/mission/*.yaml: 로봇이 recycle/policies 로 알려 준다
  private async loadPolicies() {
    const reply = await this.host.callService('recycle/policies', {}).catch(() => null);  // 로봇이 아직 안 붙었다 — 다음에 다시
    if (!Array.isArray(reply?.policies)) return;
    this.known = reply.policies.length > 0;
    this.panel.showPolicies({ policies: reply.policies, default: reply.default ?? '' });
  }
}
