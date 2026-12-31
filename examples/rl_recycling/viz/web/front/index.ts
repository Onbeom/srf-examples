import type { MissionHost } from './mission/MissionHost.ts';
import { MissionPlugin } from './mission/MissionPlugin.ts';
import type { RecycleHost } from './recycle/RecycleHost.ts';
import { RecyclePlugin } from './recycle/RecyclePlugin.ts';
import { RlPlugin, type RlHost } from './rl/RlPlugin.ts';

export default {
  recycle: (host: RecycleHost) => new RecyclePlugin(host),
  mission: (host: MissionHost) => new MissionPlugin(host),
  rl: (host: RlHost) => new RlPlugin(host),
};
