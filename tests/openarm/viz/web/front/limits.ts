// What robot_description says of the joints

/** rad and N·m, a finger m and N. effort: the most its motor may give, 0 = not told */
export interface Limits { linear: boolean; lower: number; upper: number; effort: number }

/** so near a joint is there */
export const nearOf = (linear?: boolean) => (linear ? 0.0005 : 0.005);

/** the joints that move by themselves: the second finger follows the first (mimic) */
export function limitsOf(urdf: string) {
  const joints = new Map<string, Limits>();
  for (const joint of new DOMParser().parseFromString(urdf, 'text/xml').querySelectorAll('robot > joint')) {
    const limit = joint.querySelector('limit');
    if (!limit || joint.querySelector('mimic')) continue;
    joints.set(joint.getAttribute('name')!, { linear: joint.getAttribute('type') === 'prismatic', lower: Number(limit.getAttribute('lower')), upper: Number(limit.getAttribute('upper')), effort: Number(limit.getAttribute('effort')) });
  }
  return joints;
}
