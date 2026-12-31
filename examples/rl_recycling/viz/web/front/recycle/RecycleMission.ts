import { t } from 'srf-viz/i18n';
import { RecycleAction, type RecycleActionHost } from './RecycleAction.ts';

/** Starts and stops the recycling mission of the robot (mission_manager) */
export class RecycleMission {
  private readonly action: RecycleAction;

  constructor(host: RecycleActionHost, private readonly tell: (text: SrfViz.Said, level: string) => void) { this.action = new RecycleAction(host, tell); }

  // 명령 문장에 " policy=이름" 을 붙인다
  async start(command: string, policy: string) {
    const text = `${command}${policy ? ` policy=${policy}` : ''}`;
    this.tell(t('rl_recycling.common.sending', text), 'warn');
    try {
      const { accepted, error } = await this.action.start({ text }, text);
      this.tell(accepted ? t('rl_recycling.recycle.accepted', text) : t('rl_recycling.common.refused', error || t('rl_recycling.common.unknown')), accepted ? 'ok' : 'bad');
    } catch (error) {
      this.gone(error);
    }
  }

  async stop() {
    try {
      const { success, message } = await this.action.stop();
      this.tell(success ? t('rl_recycling.recycle.asked_it_to_stop') : t('rl_recycling.common.stop_2', message), success ? 'warn' : 'bad');
    } catch (error) {
      this.gone(error);
    }
  }

  private gone(error: unknown) { this.tell(t('rl_recycling.recycle.rpc_failed', (error as Error).message), 'bad'); }
}
