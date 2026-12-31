import { t, type Said } from 'srf-viz/i18n';

/** What the nodes say is English "text: names": only the text is translated */
export const told = (text: string): Said => { const at = text.indexOf(': '); return at < 0 ? t(text) : t((tr) => tr(text.slice(0, at)) + text.slice(at)); };
