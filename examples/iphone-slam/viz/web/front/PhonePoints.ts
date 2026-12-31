import { t } from 'srf-viz/i18n';
import { liveOf } from './cloud.ts';
import { POINTS, type PhoneHost } from './PhoneHost.ts';

/** 3D 탭: 폰이 지금 보는 점 구름 (pointcloud). 받은 장마다 한 번 풀고, 폰의 프레임을 map 으로 옮겨 그린다 (realsense-srf viz/web/front/LivePoints.ts 와 같은 방식) */
export class PhonePoints implements SrfViz.Overlay {
  readonly key = 'phone_points';
  readonly topics = [POINTS];
  readonly label = t('iphone-slam.phone_points.iphone_point_cloud_what_it');
  readonly tool = 'Points';
  readonly color = '#4fc3f7';
  readonly order = 21;

  constructor(private readonly host: PhoneHost) {}

  draw2d() {}

  draw3d(_: CanvasRenderingContext2D, info: SrfViz.View3d) {
    const cloud = this.host.latest(POINTS), pose = cloud?.fields && this.host.frameTransform3d(cloud.header.frame);
    if (!cloud || !pose) return;
    const live = liveOf(cloud);
    if (!live?.count) return;
    const key = JSON.stringify(pose);
    if (live.pose !== key) {
      const { r, t } = pose, { local, world } = live;
      for (let i = 0; i < live.count * 3; i += 3) {
        const x = local[i], y = local[i + 1], z = local[i + 2];
        world[i] = r[0] * x + r[1] * y + r[2] * z + t[0];
        world[i + 1] = r[3] * x + r[4] * y + r[5] * z + t[1];
        world[i + 2] = r[6] * x + r[7] * y + r[8] * z + t[2];
      }
      live.pose = key;
    }
    info.drawPoints({ key: 'phone_points', xyz: live.world, color: live.rgb8, channels: 3, count: live.count, frame: { x: 0, y: 0, z: 0, yaw: 0 }, size: [14, 1.5, 4] });
  }
}
