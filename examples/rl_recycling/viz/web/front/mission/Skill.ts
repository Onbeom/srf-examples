export interface Skill { name: string; title: string; state: string; since: number; detail?: string; uses?: string[]; continuous?: boolean; blocked?: string; result?: Record<string, unknown> }
/** skills/status of the mission_manager */
export interface SkillStatus { now: number; skills?: Skill[]; poses?: { name: string; title: string }[]; actions?: { name: string; title: string }[]; resources?: Record<string, string> }
