import { t } from 'srf-viz/i18n';
import definePhoneCamera, { type PhoneCamera } from './PhoneCamera.ts';
import { COLOR, POINTS, type PhoneHost } from './PhoneHost.ts';
import { PhonePoints } from './PhonePoints.ts';

/** 'iPhone 카메라' 탭: 색 영상과 점 구름을 나란히 (PhoneCamera.ts). 3D 탭: 폰이 지금 보는 점 구름 (PhonePoints.ts) */
export class PhonePointsPlugin implements SrfViz.PluginDefinition {
  readonly main: SrfViz.PluginMain;
  readonly overlays: SrfViz.Overlay[];
  /** 탭이 보인다 */
  private seen = false;

  constructor(private readonly host: PhoneHost) {
    const { window } = host, phone = Object.assign(window.document.createElement(definePhoneCamera(window)) as PhoneCamera, { active: () => this.seen });
    this.main = {
      id: 'phone_camera', title: t('iphone-slam.phone_points.iphone_camera'), apps: 'none', factory: phone,
      connected: () => { this.seen = true; window.setTimeout(() => this.receive(), 300); },  // 0.3 초 뒤: iPhone 탭은 자기가 안 보이면 색 영상 구독을 끈다. 그 탭이 끈 다음에
      disconnected: () => { this.seen = false; },
    };
    this.overlays = [new PhonePoints(host)];
    host.registerTopic({ name: COLOR, kind: 17, qos: 'sensor', source: 'iPhone' }).catch(() => {});
    host.subscribe(COLOR, (image) => phone.color(image));
    host.subscribe(POINTS, (cloud) => phone.points(cloud), { kind: 21, qos: 'sensor' });
  }

  /** 두 토픽을 받는다. 왼쪽 목록에서 앱별로 꺼 둔 것도 있을 수 있다 */
  private receive() {
    const { host } = this;
    for (const name of [COLOR, POINTS]) for (const app of ['', ...(host.topicInfo(name)?.muted ?? [])]) host.callService('topic/subscribe', app ? { name, app } : { name }).catch(() => {});
  }
}
