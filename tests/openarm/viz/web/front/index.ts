import { t } from 'srf-viz/i18n';
import { armView, type ArmViewHost } from './arm_view.ts';
import defineArms, { type Arms, type Drive } from './Arms.ts';

type ArmsHost = {
  onTopic(name: 'joint_states', callback: (message: SrfViz.Messages[7]) => void): () => void;
  latest(name: 'robot_description'): { data: string } | undefined;
  rpc(method: 'openarm/start'): ReturnType<Drive['start']>;
  rpc(method: 'openarm/move', params: Parameters<Drive['move']>[0]): ReturnType<Drive['move']>;
  rpc(method: 'openarm/stop'): ReturnType<Drive['stop']>;
  rpc(method: 'openarm/plan', params: Parameters<Drive['plan']>[0], timeoutMs: number): ReturnType<Drive['plan']>;
  rpc(method: 'openarm/execute', params: Parameters<Drive['execute']>[0]): ReturnType<Drive['execute']>;
  rpc(method: 'openarm/alive', params: Parameters<Drive['alive']>[0], timeoutMs: number): ReturnType<Drive['alive']>;
} & ArmViewHost;

export const plugins = {
  /** 두 팔의 관절 값, 그리고 슬라이더로 움직이기. 관절의 이름은 joint_states 에서, 종류와 한계는 robot_description 에서 */
  openarm(host: ArmsHost) {
    const arms = document.createElement(defineArms(window)) as Arms;
    arms.drive = {
      start: () => host.rpc('openarm/start'),
      move: (goal) => host.rpc('openarm/move', goal),
      stop: () => host.rpc('openarm/stop'),
      plan: (ask) => host.rpc('openarm/plan', ask, 15000),
      execute: (ask) => host.rpc('openarm/execute', ask),
      alive: (ask) => host.rpc('openarm/alive', ask, 2000),
    };
    host.addPanel(t('openarm.panel')).append(arms);
    host.onTopic('joint_states', ({ names, positions }) => arms.show(names, positions, host.latest('robot_description')?.data ?? ''));
    armView(host, arms);
    window.addEventListener('app-reference', () => arms.clear());  // 다른 App 의 값을 남겨 두지 않는다
  },
};
