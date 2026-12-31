// <rl-recycling-detection>: the detection server, as the object-detector app tells it. It measures the server's /health every 3 s and publishes object_detector/status
//   브라우저는 서버에 직접 붙지 않는다
import { elementDefine, onConnectedAfter, onConnectedBody, query } from '@dooboostore/simple-web-component';
import { t } from 'srf-viz/i18n';
import { setLevel } from 'srf-viz/util';
import { field } from '../field.ts';

interface Status {
  server?: { ok: boolean; url?: string; ms: number; error?: string }; chosen?: string; model?: string; watching?: boolean; error?: string;
  rate?: { realsense?: number }; round_ms?: { realsense?: number };
}

export interface Detection extends HTMLElement {
  /** object_detector/status */
  hear(data: string): void;
  /** shown: the time since the last news goes on */
  run(): void;
  pause(): void;
}

export default (w: SrfViz.Host['window']) => {
  const tagName = 'rl-recycling-detection';
  if (w.customElements.get(tagName)) return tagName;

  @elementDefine(tagName, { window: w })
  class DetectionImpl extends w.HTMLElement implements Detection {
    @query('.app') private app!: HTMLElement | null;
    @query('.server') private server!: HTMLElement;
    @query('.model') private model!: HTMLElement;
    @query('.rate') private rate!: HTMLElement;
    @query('.error') private error!: HTMLElement;
    private seen: { status: Status; at: number } | null = null;
    private timer = 0;

    @onConnectedBody
    render() {
      return `
        <style>rl-recycling-detection { display: contents; }</style>
        ${field('app', t('rl_recycling.rl.detector_app'))}
        ${field('server', t('rl_recycling.rl.server'))}
        ${field('model', t('rl_recycling.rl.model'))}
        ${field('rate', t('rl_recycling.rl.detection'))}
        ${field('error', t('rl_recycling.rl.error'))}
      `;
    }

    hear(data: string) {
      try { this.seen = { status: JSON.parse(data), at: performance.now() }; } catch { return; }
      this.show();
    }

    run() {
      this.show();
      this.timer = w.setInterval(() => this.show(), 1000);
    }

    pause() { w.clearInterval(this.timer); }

    @onConnectedAfter
    show() {
      const { seen, app } = this;
      if (!app) return;  // the panel was not opened yet: it is shown when it has its body
      const silent = seen ? performance.now() - seen.at : 0;
      if (!seen || silent > 10000) {
        setLevel(app, seen ? t('rl_recycling.common.lost_no_news_for_s', Math.round(silent / 1000)) : t((tr) => `${tr('rl_recycling.rl.no_news')} (${tr('rl_recycling.rl.the_object_detector_app_is')})`), 'bad');
        for (const node of [this.server, this.model, this.rate, this.error]) setLevel(node, '-');
        return;
      }
      const { server, chosen, model, watching, error, rate, round_ms } = seen.status;
      setLevel(app, t('rl_recycling.rl.connected'), 'ok');
      const address = String(server?.url || chosen || '-').replace(/^https?:\/\//, '');
      if (!server) setLevel(this.server, t((tr) => `${address} · ${tr('rl_recycling.rl.not_measured_yet')}`));
      else setLevel(this.server, server.ok ? t((tr) => `${tr('rl_recycling.rl.alive')} · ${address} · ${Math.round(server.ms)} ms`) : t((tr) => `${tr('rl_recycling.rl.cannot_be_reached')} · ${address} (${server.error || '?'})`), server.ok ? 'ok' : 'bad');
      setLevel(this.model, model || t('rl_recycling.rl.none_chosen'), model ? '' : 'bad');
      const hertz = Number(rate?.realsense) || 0, ms = Number(round_ms?.realsense) || 0;
      setLevel(this.rate, watching ? t((tr) => `${tr('rl_recycling.rl.on')} · ${hertz.toFixed(1)} Hz · ${Math.round(ms)} ms`) : t('rl_recycling.rl.resting_the_mission_turns_it'), watching ? 'ok' : '');
      setLevel(this.error, error || t('rl_recycling.common.none'), error ? 'bad' : '');
    }
  }

  return tagName;
};
