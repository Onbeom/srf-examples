import { t } from 'srf-viz/i18n';
import defineDetection, { type Detection } from './Detection.ts';
import definePolicy, { NAV, PICK, type Diagnostics, type Policy } from './Policy.ts';
import { PolicySwitch } from './PolicySwitch.ts';

export type RlHost = {
  subscribe(name: 'diagnostics', callback: (message: Diagnostics) => void): () => void;
  subscribe(name: 'object_detector/status', callback: (message: SrfViz.Messages[2]) => void, options: SrfViz.TopicOptions): () => void;
} & SrfViz.Host;

/** 학습한 정책 (주행 · 집기) 과 검출 서버 */
export class RlPlugin implements SrfViz.PluginDefinition {
  readonly menu: [SrfViz.PluginMenu<Policy>, SrfViz.PluginMenu<Detection>];

  constructor(private readonly host: RlHost) {
    const { window } = host, { document } = window;
    const policy = document.createElement(definePolicy(window)) as Policy, detection = document.createElement(defineDetection(window)) as Detection;
    Object.assign(policy, { askFolder: () => this.askFolder(), switches: {
      nav: new PolicySwitch(host, t('rl_recycling.rl.driving_policy'), NAV, 'FollowPath.enable'), pick: new PolicySwitch(host, t('rl_recycling.rl.picking'), PICK, 'enable'),
    } });
    this.menu = [
      { title: t('rl_recycling.rl.learned_policy_rl'), factory: policy, connected: () => policy.run(), disconnected: () => policy.pause() },
      { title: t('rl_recycling.rl.detection_server'), factory: detection, connected: () => detection.run(), disconnected: () => detection.pause() },
    ];
    host.subscribe('diagnostics', (message) => policy.hear(message));
    host.references.subscribe(() => policy.forget());
    // 내는 쪽이 로봇이 아니라 object-detector 앱이라 보는 로봇으로 거르지 않는다
    host.subscribe('object_detector/status', ({ data }) => detection.hear(data), { allOrigins: true });
  }

  private async askFolder() {
    const reply = await this.host.getParameters(NAV, ['FollowPath.policy_folder']).catch(() => null);
    return (reply?.values?.['FollowPath.policy_folder'] as string | undefined) ?? null;
  }
}
