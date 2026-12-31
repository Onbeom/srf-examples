import { t } from 'srf-viz/i18n';
import { drawCloudAt } from 'srf-viz/points3d';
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
    if (cloud && pose) drawCloudAt(info, this.key, cloud, pose);
  }
}
