import { HandheldPlugin, type HandheldHost } from './HandheldPlugin.ts';

export default { handheld: (host: HandheldHost) => new HandheldPlugin(host) };
