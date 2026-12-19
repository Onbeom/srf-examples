// 로봇 이름 (App 이름 = 로봇의 $HOSTNAME) 에 사용자가 붙인 표시 이름. 이 브라우저에만 저장한다 (localStorage).
const KEY = 'srf.robotAliases';

function read() {
  try { return JSON.parse(localStorage.getItem(KEY) || '{}') || {}; } catch { return {}; }
}

export function alias(name) { return read()[name] || name; }

export function setAlias(name, label) {
  const all = read();
  const value = String(label || '').trim();
  if (value && value !== name) all[name] = value; else delete all[name];
  try { localStorage.setItem(KEY, JSON.stringify(all)); } catch { /* 이번만 */ }
  window.dispatchEvent(new CustomEvent('robot-aliases'));
}

// 표시: "별칭 (이름)" — 별칭이 없으면 이름만
export function label(name) { const shown = alias(name); return shown === name ? name : `${shown} (${name})`; }
