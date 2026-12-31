import { t } from 'srf-viz/i18n';
import type { Policy } from './Recycle.ts';
import type { RecycleHost } from './RecycleHost.ts';

/** Starts and stops the recycling mission of the robot (mission_manager) */
export class RecycleMission {
  constructor(private readonly host: RecycleHost, private readonly tell: (text: SrfViz.Said, level: string) => void) {}

  // 명령 문장에 " policy=이름 fallback=on|off" 를 붙인다 (mission_manager run)
  /** fallback: 'policy' = as the policy says, 'on', 'off' */
  async start(command: string, policy: Policy | undefined, fallback: string) {
    const text = `${command}${policy ? ` policy=${policy.name}` : ''}${policy?.vla && fallback !== 'policy' ? ` fallback=${fallback}` : ''}`;
    this.tell(t((tr) => `${tr('recycling-ws.mission.sending')}: ${text}`), 'warn');
    try {
      const { accepted, error } = await this.host.callService('recycle/start', { text });
      this.tell(accepted ? t((tr) => `${tr('recycling-ws.recycle.accepted')}: ${text}`) : t((tr) => `${tr('recycling-ws.mission.refused')}: ${error || tr('recycling-ws.mission.unknown')}`), accepted ? 'ok' : 'bad');
    } catch (error) {
      this.gone(error);
    }
  }

  async stop() {
    try {
      const { success, message } = await this.host.callService('recycle/stop', {});
      this.tell(success ? t('recycling-ws.recycle.stop_request') : t((tr) => `${tr('recycling-ws.mission.stop')}: ${message}`), success ? 'warn' : 'bad');
    } catch (error) {
      this.gone(error);
    }
  }

  private gone(error: unknown) { this.tell(t((tr) => `${tr('recycling-ws.recycle.rpc_failed')}: ${(error as Error).message}`), 'bad'); }
}