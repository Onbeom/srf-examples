import { t } from 'srf-viz/i18n';
import type { RecycleHost } from './RecycleHost.ts';

/** Starts and stops the recycling mission of the robot (mission_manager). 브라우저는 srf action 을 직접 못 부르므로 viz-web RPC (recycle/start|stop) 를 거친다 */
export class RecycleMission {
  constructor(private readonly host: RecycleHost, private readonly tell: (text: SrfViz.Said, level: string) => void) {}

  // 명령 문장에 " policy=이름" 을 붙인다
  async start(command: string, policy: string) {
    const text = `${command}${policy ? ` policy=${policy}` : ''}`;
    this.tell(t('rl_recycling.common.sending', text), 'warn');
    try {
      const { accepted, error } = await this.host.callService('recycle/start', { text });
      this.tell(accepted ? t('rl_recycling.recycle.accepted', text) : t('rl_recycling.common.refused', error || t('rl_recycling.common.unknown')), accepted ? 'ok' : 'bad');
    } catch (error) {
      this.gone(error);
    }
  }

  async stop() {
    try {
      const { success, message } = await this.host.callService('recycle/stop', {});
      this.tell(success ? t('rl_recycling.recycle.asked_it_to_stop') : t('rl_recycling.common.stop_2', message), success ? 'warn' : 'bad');
    } catch (error) {
      this.gone(error);
    }
  }

  private gone(error: unknown) { this.tell(t('rl_recycling.recycle.rpc_failed', (error as Error).message), 'bad'); }
}