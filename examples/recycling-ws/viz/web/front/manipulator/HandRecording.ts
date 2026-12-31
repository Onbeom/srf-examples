import { t } from 'srf-viz/i18n';
import { DEG } from './joints.ts';
import type { ManipulatorHost } from './ManipulatorHost.ts';

const key = (name: string) => `recycling-ws.manipulator.${name}`;
/** the text box the lines go to */
export interface RecordSheet {
  begin(head: string): void;
  add(line: string, scroll: boolean): void;
  tellRecord(text: SrfViz.Said): void;
}

// 녹화 구역 (사용자 2026-12-10): 토크를 풀고 손으로 움직인 팔을 0.1 s 마다 글 상자에 한 줄씩 (도 단위) — 복사해서 자세 · 행동으로 쓴다
//   바로 · 5 초 뒤 · 10 초 뒤 (손을 팔에 가져갈 시간). 녹화 중 · 카운트다운 중 다시 누르면 멈춘다
export class HandRecording {
  private recording: { start: number; last: number; lines: number } | null = null;
  private countdown: { left: number; timer: number } | null = null;

  constructor(private readonly host: ManipulatorHost, private readonly sheet: RecordSheet) {}

  get on() { return this.recording !== null; }

  /** measured: rad */
  hear(measured: number[], gripMm: string) {
    const { recording, sheet } = this;
    if (!recording || Date.now() - recording.last < 100) return;
    recording.last = Date.now();
    ++recording.lines;
    sheet.add(`${((recording.last - recording.start) / 1000).toFixed(1).padStart(5, ' ')}s  ${measured.map((value, index) => `j${index + 1} ${(value * DEG).toFixed(1).padStart(6, ' ')}`).join('  ')}  grip ${gripMm}mm\n`, true);
    sheet.tellRecord(t((tr) => `${tr(key('recording'))} ${recording.lines} ${tr(key('lines'))}`));
  }

  /** seconds: until it starts. While it runs or counts down: stops it */
  press(seconds: number) {
    if (this.recording || this.countdown) return this.stop();
    if (!seconds) return this.start();
    const { host, sheet } = this;
    const later = () => {
      sheet.tellRecord(t((tr) => `${countdown.left} ${tr(key('s_later_recording'))}`));
      host.beep(1000, 80);  // 1 초마다 띵 (낮고 짧게)
    };
    const countdown = this.countdown = { left: seconds, timer: host.window.setInterval(() => {
      if (--countdown.left > 0) return later();
      host.window.clearInterval(countdown.timer);
      this.start();
    }, 1000) };
    later();
  }

  private start() {
    this.countdown = null;
    this.recording = { start: Date.now(), last: 0, lines: 0 };
    this.sheet.begin(`# 팔 녹화 ${new Date().toLocaleString()} — 시각(s) · joint1~4 (도) · 그리퍼 (mm)\n`);
    this.sheet.tellRecord(t(key('recording_0_lines')));
    this.host.beep(2000, 150);  // 로봇이 삑 — 손으로 움직이기 시작하라는 신호 (사용자 2026-12-10)
  }

  stop() {
    const { recording, countdown, host, sheet } = this;
    if (countdown) host.window.clearInterval(countdown.timer);
    if (recording) {
      sheet.add(`# 끝 — ${recording.lines} 줄 (${((Date.now() - recording.start) / 1000).toFixed(1)} s)\n`, false);
      host.beep(1500, 100);  // 멈춤은 삑삑 (두 번)
      host.window.setTimeout(() => host.beep(1500, 100), 250);
    }
    sheet.tellRecord(recording ? t((tr) => `${tr(key('paused'))} — ${recording.lines} ${tr(key('lines'))}`) : t(key('cancel')));
    this.countdown = this.recording = null;
  }
}
