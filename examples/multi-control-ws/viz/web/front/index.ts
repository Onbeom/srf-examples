import { t } from 'srf-viz/i18n';
import defineFleet, { type Fleet, type Reply, type Status } from './Fleet.ts';

// 미션 패널 (viz 중앙 서버의 배차 · 교통 관제 — viz/nodes/dispatcher · traffic_scheduler): lessons 21 의 재배정 미션.
//   로봇이 붙으면 배차가 공유 지도 (artifacts/viz/maps) 를 넣고 출발점에서 localization 을 켠다 → 준비.
//   계획: keep (J17 을 처음 담당이 그대로) · reassign (가장 빨리 끝낼 로봇, 담당이 바뀌면 인계 초를 더한다). 시작하면 주문마다 정한 시각에 보낸다.
//   교통: 로봇마다 그래프 경로를 정점 하나씩 — 다음 정점 · 공용 구간 (C · E · D · W) 을 다른 로봇이 쓰면 기다린다.
type FleetHost = {
  rpc(method: 'fleet/status', params: object): Promise<Status>;
  rpc(method: `fleet/${string}`, params: object): Promise<Reply>;
} & SrfViz.Host;

export const plugins = {
  fleet(host: FleetHost) {
    const fleet = document.createElement(defineFleet(window)) as Fleet;
    fleet.call = (method, params = {}) => host.rpc(`fleet/${method}`, params);
    host.addPanel(t('multi-control-ws.fleet.fleet_mission'), { allApps: true }).append(fleet);
    const refresh = async () => {
      const status = await host.rpc('fleet/status', {}).catch(() => undefined);  // viz 가 다시 붙는 중
      if (status !== undefined) fleet.show(status);
    };
    refresh();
    setInterval(refresh, 500);
  },
};
