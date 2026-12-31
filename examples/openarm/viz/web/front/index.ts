import type { PhoneTeleopHost } from './teleop/PhoneTeleopHost.ts';
import { PhoneTeleopPlugin } from './teleop/PhoneTeleopPlugin.ts';

export default {
  /** 폰으로 두 팔 움직이기. OpenArm 칸 (openarm-srf) 이 보낸 길도 그 탭에 보인다 */
  iphone_imu_arm_teleop: (host: PhoneTeleopHost, entry: { options: Record<string, string> }) => new PhoneTeleopPlugin(host, entry.options),
};
