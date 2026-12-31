import { FleetPlugin, type FleetHost } from './FleetPlugin.ts';

export default { fleet: (host: FleetHost) => new FleetPlugin(host) };
