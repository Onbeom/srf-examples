import type { SwarmHost } from './SwarmHost.ts';

/** JSON 을 담은 String 토픽을 모든 조장에게서. JSON 이 아닌 것은 버린다 */
export const listen = <T>(host: SwarmHost, topic: string, run: (told: T, origin: string) => void) => host.subscribe(topic, (message, origin) => {
  let told: T;
  try { told = JSON.parse((message as { data: string }).data); } catch { return; }
  run(told, origin);
}, { kind: 2, allOrigins: true });
