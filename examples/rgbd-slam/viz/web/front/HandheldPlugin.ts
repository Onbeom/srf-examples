import { drawSlamConfig, SlamConfigReader, type SlamConfigHost } from 'srf-map';
import { t } from 'srf-viz/i18n';
import { elementOf } from 'srf-viz/util';
import defineHandheld, { type Handheld } from './Handheld.ts';

export type HandheldHost = {
  subscribe(name: `handheld/${string}`, callback: (message: { data: string }) => void): () => void;
  callService(name: 'handheld/start' | 'handheld/stop'): Promise<{ ok?: boolean; error?: string }>;
} & SlamConfigHost;

/** 테스트 패널 (rgbd_slam_real): 시작 → 5 초 뒤 그 자리에서 SLAM · 기록을 새로 시작, 끝 → 기록을 닫는다. 화면은 Handheld.ts, 그 아래에 지금 SLAM 구성 */
export class HandheldPlugin implements SrfViz.PluginDefinition {
  readonly menu: SrfViz.PluginMenu;

  constructor(private readonly host: HandheldHost) {
    const { document } = host.window, panel = elementOf(document)('div'), setup = elementOf(document)('div');
    const handheld = document.createElement(defineHandheld(host.window)) as Handheld;
    handheld.call = (method) => this.call(method);
    panel.style.display = 'contents';  // 두 칸 사이는 패널의 간격 그대로
    panel.append(handheld, setup);
    const config = new SlamConfigReader(host, (now) => drawSlamConfig(setup, now, { slow: 25 }));  // 25 아래면 빨갛게: 장 사이가 벌어지면 돌기를 놓친다
    this.menu = { title: t('rgbd-slam.handheld.panel'), factory: panel, connected: () => config.start(), disconnected: () => config.stop() };
    // 가려져 있어도 듣는다: 카메라를 들고 떨어져 있으면 소리로 안다
    host.subscribe('handheld/rates', ({ data }) => handheld.rates(data));
    host.subscribe('handheld/phone_align', ({ data }) => handheld.align(data));
    host.subscribe('handheld/session', ({ data }) => handheld.session(data));
  }

  private async call(method: 'start' | 'stop') {
    const { host } = this, reply = await host.callService(`handheld/${method}`).catch((error: Error) => ({ error: error.message }));
    if (reply?.error) host.toast(reply.error);
  }
}
