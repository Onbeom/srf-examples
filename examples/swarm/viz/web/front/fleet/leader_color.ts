export const LEADER_COLORS: Record<string, string> = { leader1: '#ff9a3c', leader2: '#4aa3ff' };
const NO_LEADER = '#ff5252';
export const leaderColor = (name: string) => LEADER_COLORS[name] || (name ? '#9fe870' : NO_LEADER);
