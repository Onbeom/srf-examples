import { DeviceStatus } from 'srf-viz/device_status';
import { t } from 'srf-viz/i18n';
import { ArmScene } from './ArmScene.ts';
import { PhoneArm } from './PhoneArm.ts';
import type { PhoneTeleopHost } from './PhoneTeleopHost.ts';
import defineTeleop, { DIALS, type Teleop } from './Teleop.ts';

const NODE = 'iPhone arm teleop';  // its name on `diagnostics`

/** The tab "Move the arms by phone": the IMU of both iPhones, start and stop of the node iphone_imu_arm_teleop, and the arms as they go (viz/web/iphone_imu_arm_teleop_web_plugin.hpp) */
export class PhoneTeleopPlugin implements SrfViz.PluginDefinition {
  private readonly phones: PhoneArm[];
  private readonly teleop: Teleop;
  private readonly status: DeviceStatus;
  private timer = 0;
  readonly main: SrfViz.PluginMain;

  /** controllers: phone → the controller of its arm (configs/teleop.yaml) */
  constructor(private readonly host: PhoneTeleopHost, controllers: Record<string, string>) {
    const { window } = host;
    this.phones = Object.entries(controllers).map(([phone, controller]) => new PhoneArm(host, phone, controller));
    const scene = new ArmScene(host, this.phones);
    this.teleop = window.document.createElement(defineTeleop(window)) as Teleop;
    this.teleop.phones = this.phones.map(({ motion }) => motion);
    this.teleop.arms = scene.canvas;
    this.command();
    this.status = new DeviceStatus(host, NODE, () => this.show());
    host.references.subscribe(() => { this.teleop.letGo(); this.forget(); for (const { motion } of this.phones) motion.imu(null); });
    this.main = {
      title: t('teleop.title'),
      factory: this.teleop,
      connected: () => {
        scene.start();
        this.timer = window.setInterval(() => this.tick(), 1000);
        this.tick();
      },
      disconnected: () => {
        scene.stop();
        window.clearInterval(this.timer);
      },
    };
  }

  /** what the buttons and the sliders of the tab do */
  private command() {
    const { host, teleop } = this;
    const done = (method: 'teleop/start' | 'teleop/stop') => host.callService(method).then(({ error }) => error ?? '', (error: Error) => error.message);
    teleop.start = async () => { const why = await done('teleop/start'); return why && t('teleop.not_started', why); };
    teleop.stop = async () => { const why = await done('teleop/stop'); return why && t('teleop.not_stopped', why); };
    teleop.set = async (dial, value) => {
      const { results } = await host.setParameters('iphone_imu_arm_teleop', { [dial]: value }).catch((error: Error) => ({ results: [{ successful: false, reason: error.message }] }));
      return results?.[0]?.successful ? '' : t('teleop.not_set', results?.[0]?.reason ?? '');
    };
  }

  private tick() {
    for (const { motion } of this.phones) motion.tick();
    if (!this.status.now) this.forget();
  }

  private forget() {
    this.teleop.show(null, '');
    for (const { name } of DIALS) this.teleop.dial(name, null);
    for (const { motion } of this.phones) motion.turned('-'), motion.calibration('-', 0);
  }

  private show() {
    const { teleop, phones } = this, get = (key: string) => this.status.value(key), message = this.status.now!.message, at = message.indexOf(': ');
    const arms = (which: (phone: string) => boolean) => phones.filter(({ phone }) => which(phone)).map(({ motion }) => motion.arm);
    const waiting = arms((phone) => get(`${phone}/waiting`) === 'true'), stands = (phone: string) => !['', '-'].includes(get(`${phone}/blocked`)), blocked = arms(stands), slow = arms((phone) => get(`${phone}/slow`) === 'true' && !stands(phone));
    const step = (phone: string) => (get(`${phone}/waiting`) === 'true' ? '-' : get(`${phone}/calibration`)), calibrating = arms((phone) => !['-', 'done'].includes(step(phone)));
    teleop.show(get('state') === 'active', at < 0 ? '' : message.slice(at + 2), { waiting, calibrating, blocked, slow });
    for (const { name } of DIALS) teleop.dial(name, get(name) === '-' ? null : Number(get(name)), Number(get(`${name}_limit`)) || undefined);
    for (const one of phones) {
      const { phone, motion } = one, why = get(`${phone}/unreachable`);
      one.unreachable = why === '-' ? '' : why;
      motion.turned(get(`${phone}/turned`));
      motion.calibration(step(phone), Number(get(`${phone}/calibration_left`)) || 0);
    }
  }
}
