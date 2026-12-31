import type { SwarmHost } from './SwarmHost.ts';
import { SwarmPlugin } from './SwarmPlugin.ts';

export default { swarm: (host: SwarmHost) => new SwarmPlugin(host) };
