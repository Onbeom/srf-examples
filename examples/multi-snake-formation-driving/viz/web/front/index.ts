import type { FormationHost } from './FormationHost.ts';
import { FormationPlugin } from './FormationPlugin.ts';

export default { formation: (host: FormationHost) => new FormationPlugin(host) };
