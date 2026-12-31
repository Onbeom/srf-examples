import { t } from 'srf-viz/i18n';

/** Switches one learned policy of the robot on and off. on = what the robot says, not what was pressed; null = not known */
export class PolicySwitch {
  on: boolean | null = null;

  constructor(private readonly host: SrfViz.Host, readonly label: SrfViz.Said, private readonly node: string, private readonly parameter: string) {}

  async turn() {
    if (this.on === null) return;
    const { host, label } = this, next = !this.on;
    try {
      const reply = await host.setParameters(this.node, { [this.parameter]: next });
      const failed = reply.results?.find(({ successful }) => !successful);
      host.toast(failed ? t('rl_recycling.rl.not_changed', label, failed.reason) : next ? t('rl_recycling.rl.asked_to_turn_on', label) : t('rl_recycling.rl.asked_to_turn_off', label));
    } catch (error) {
      host.toast(t('rl_recycling.rl.not_changed', label, (error as Error).message));
    }
  }
}
