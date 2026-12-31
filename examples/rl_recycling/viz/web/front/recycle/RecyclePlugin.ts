import { t } from 'srf-viz/i18n';
import defineRecycle, { type Recycle } from './Recycle.ts';
import type { RecycleHost } from './RecycleHost.ts';
import { RecycleMission } from './RecycleMission.ts';

const nameOf = (origin: string) => origin.split('#')[0];

/** 분리수거 패널: 시작 · 중지와 미션 정책 */
export class RecyclePlugin implements SrfViz.PluginDefinition {
  private readonly panel: Recycle;
  private known = false;
  private followed = false;
  private robot: string;  // the name of the ★: 다시 켜면 꼬리표 (이름#id) 는 바뀌어도 이름은 그대로다
  private chosen = '';    // the policy to pick again when the list of the same robot comes
  readonly menu: SrfViz.PluginMenu<Recycle>;

  constructor(private readonly host: RecycleHost) {
    const { window } = host, panel = this.panel = window.document.createElement(defineRecycle(window)) as Recycle;
    panel.mission = new RecycleMission(host, (text, level) => panel.tell(text, level));
    this.menu = { title: t('rl_recycling.recycle.recycling'), factory: panel, connected: () => panel.run(), disconnected: () => panel.pause() };
    this.robot = nameOf(host.reference());
    window.setInterval(() => { if (!this.known) this.loadPolicies(); }, 3000);
    this.loadPolicies();
    this.followMission();
    host.subscribe('recycle/status', ({ data }) => {
      try { panel.hear(JSON.parse(data)); } catch { /* not JSON */ }
    });
    // 상태는 바뀔 때만 온다 → 살아 있는지는 그 로봇이 1 초마다 내는 diagnostics 로 안다
    host.subscribe('diagnostics', () => panel.alive());
    host.references.subscribe((origin) => {
      const name = nameOf(origin);
      this.chosen = name === this.robot ? panel.chosen || this.chosen : '';
      this.robot = name;
      panel.forget();
      this.known = false;
      panel.showPolicies({ policies: [], default: '' });  // 앞 로봇의 정책 이름을 새 로봇에 보내지 않는다
      this.loadPolicies();
    });
  }

  // 붙은 앱이 둘이라 (로봇 · object-detector) 먼저 온 쪽이 대상이 된다. 아무도 고르지 않았으면 미션을 가진 앱을 고른다. 처음 한 번만: 미션 중에 다른 로봇의 상태가 와도 [중지] 가 갈 곳은 그대로다
  private followMission() {
    const { host } = this;
    host.subscribe('recycle/status', (_message, origin) => {
      if (this.followed || !origin || host.router.getSearchParams().getAll('targets').length) return;
      this.followed = true;
      host.setReference(origin);
      for (const other of host.targets()) if (other !== origin) host.setTarget(other, false);
    }, { allOrigins: true });
  }

  // configs/policy/mission/*.yaml: 로봇이 recycle/policies 로 알려 준다
  private async loadPolicies() {
    const { host } = this, asked = host.reference(), reply = await host.callService('recycle/policies', {}).catch(() => null);  // 로봇이 아직 안 붙었다 — 다음에 다시
    if (host.reference() !== asked || !Array.isArray(reply?.policies)) return;  // 늦게 온 앞 로봇의 답은 버린다
    this.known = true;
    this.panel.showPolicies({ policies: reply.policies, default: reply.default ?? '' }, this.chosen);
    this.chosen = '';
  }
}
