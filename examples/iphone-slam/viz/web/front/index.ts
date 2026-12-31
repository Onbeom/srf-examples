import type { PhoneHost } from './PhoneHost.ts';
import { PhonePointsPlugin } from './PhonePointsPlugin.ts';

export default { phone_points: (host: PhoneHost) => new PhonePointsPlugin(host) };
