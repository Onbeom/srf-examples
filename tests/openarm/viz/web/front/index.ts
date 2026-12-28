import { t } from 'srf-viz/i18n';
import defineArms, { type Arms } from './Arms.ts';

type ArmsHost = {
  onTopic(name: 'joint_states', callback: (message: SrfViz.Messages[7]) => void): () => void;
  latest(name: 'robot_description'): { data: string } | undefined;
} & SrfViz.Host;

export const plugins = {
  /** 두 팔의 관절 값: 보기만 한다. 관절의 이름은 joint_states 에서, 종류와 한계는 robot_description 에서 */
  openarm(host: ArmsHost) {
    const arms = document.createElement(defineArms(window)) as Arms;
    host.addPanel(t('openarm.panel')).append(arms);
    host.onTopic('joint_states', ({ names, positions }) => arms.show(names, positions, host.latest('robot_description')?.data ?? ''));
    window.addEventListener('app-reference', () => arms.clear());  // 다른 App 의 값을 남겨 두지 않는다
  },
};
