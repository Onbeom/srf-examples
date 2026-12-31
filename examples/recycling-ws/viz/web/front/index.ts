import { ManipulatorPlugin } from './manipulator/ManipulatorPlugin.ts';
import type { ManipulatorHost } from './manipulator/ManipulatorHost.ts';
import type { MissionHost } from './mission/MissionHost.ts';
import { MissionPlugin } from './mission/MissionPlugin.ts';
import type { MoveItHost } from './moveit/MoveItHost.ts';
import { MoveItPlugin } from './moveit/MoveItPlugin.ts';
import type { RecycleHost } from './recycle/RecycleHost.ts';
import { RecyclePlugin } from './recycle/RecyclePlugin.ts';
import { VlaPlugin } from './vla/VlaPlugin.ts';
import type { VlaHost } from './vla/VlaRows.ts';

export default {
  moveit: (host: MoveItHost) => new MoveItPlugin(host),
  manipulator: (host: ManipulatorHost) => new ManipulatorPlugin(host),
  recycle: (host: RecycleHost) => new RecyclePlugin(host),
  mission: (host: MissionHost) => new MissionPlugin(host),
  vla: (host: VlaHost) => new VlaPlugin(host),
};
