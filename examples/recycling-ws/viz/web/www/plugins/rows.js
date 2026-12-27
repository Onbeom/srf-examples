import { t } from '../i18n.js';
import { row, setLevel } from './util.js';

// 서버에 묻는 패널 (VLA 등) 이 같이 쓰는 줄: 응답 원문 상자 · 서버 상태 · 요청 통계 · 마지막 요청 시각
// 마지막 응답 원문 — 늘 갱신하는 텍스트 상자 (끌어서 늘려 본다). JSON 이면 들여 쓴다
export function textArea(body, label) {
  const t = document.createElement('textarea');
  t.readOnly = true;
  t.rows = 3;
  t.spellcheck = false;
  Object.assign(t.style, { width: '100%', resize: 'vertical', fontFamily: 'monospace', fontSize: '11px', whiteSpace: 'pre', boxSizing: 'border-box' });
  row(body, label).replaceChildren(t);
  return t;
}
export const pretty = (text) => { try { return JSON.stringify(JSON.parse(text), null, 1); } catch { return text || ''; } };
export const stats = (s) => (s ? t((tr) => `${tr('recycling-ws.rows.requests')} ${s.requests} · ${tr('recycling-ws.recycle.reply')} ${s.responses} · ${tr('recycling-ws.rows.mean')} ${Math.round(s.mean_ms)} ms`) : '-');
// 마지막 요청 시각 (로봇 벽시계 epoch ms) · 응답 (왕복 ms)
export const ago = (at, ms) => (at > 0 ? t((tr) => `${new Date(at).toLocaleTimeString('ko-KR', { hour12: false })} · ${tr('recycling-ws.recycle.reply')} ${Math.round(ms)} ms`) : '-');
// 서버 상태 (노드가 3 s 마다 /health 로 잰 것 — 브라우저는 서버에 직접 붙지 않는다)
export function showServer(row, h, model) {
  if (!h || typeof h !== 'object') return setLevel(row, '-');
  const host = String(h.url || '').replace(/^https?:\/\//, '');
  const at = h.at > 0 ? ` · ${new Date(h.at).toLocaleTimeString('ko-KR', { hour12: false })} ${Math.round(h.ms)} ms` : '';
  setLevel(row, h.ok ? t((tr) => `${tr('recycling-ws.rows.connected')} · ${model === undefined ? (h.name || h.model || '-') : (model || t('recycling-ws.rows.no_model_chosen'))} @ ${host}${at}`) : t((tr) => `${tr('recycling-ws.rows.disconnected')} · ${host} (${h.error || '?'})${at}`), h.ok ? 'ok' : 'bad');
}
