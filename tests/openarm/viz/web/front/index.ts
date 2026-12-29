import { t } from 'srf-viz/i18n';
import { ArmMover, type Moving } from './ArmMover.ts';
import { ArmView, type ArmViewHost } from './ArmView.ts';
import defineArms, { type Arms } from './Arms.ts';
import { teleopTab } from './teleop/index.ts';

type ArmsHost = {
  onTopic(name: 'joint_states', callback: (message: SrfViz.Messages[7]) => void): () => void;
  onTopic(name: 'diagnostics', callback: (message: SrfViz.Messages[10]) => void): () => void;
  latest(name: 'robot_description'): { data: string } | undefined;
  rpc(method: `openarm/${string}`, params: Record<string, unknown>, timeoutMs: number): Promise<Moving>;
} & ArmViewHost;

let mover: ArmMover | null = null;  // the other tab shows its moves too

export const plugins = {
  /** 두 팔의 관절마다 각도 · 부하 · 오류 · 토크, 그리고 움직이기. 관절의 이름은 joint_states 에서, 종류와 한계는 robot_description 에서 */
  openarm(host: ArmsHost) {
    const own = mover = new ArmMover((what, params) => host.rpc(`openarm/${what}`, params, 2000));
    const arms = document.createElement(defineArms(window)) as Arms;
    arms.mover = own;
    host.addPanel(t('openarm.panel')).append(arms);
    host.onTopic('joint_states', (state) => arms.show(state, host.latest('robot_description')?.data ?? ''));
    host.onTopic('diagnostics', ({ status }) => {
      const said = status.find(({ name }) => name === 'OpenArm');  // diagnostics_name of the node openarm
      if (said) arms.status(said);
    });
    new ArmView(host, own);
    window.addEventListener('app-reference', () => arms.clear());  // 다른 App 의 값을 남겨 두지 않는다
  },
  iphone_imu_arm_teleop(host: Parameters<typeof teleopTab>[0], entry: Parameters<typeof teleopTab>[1]) { teleopTab(host, entry, () => mover); },
};
