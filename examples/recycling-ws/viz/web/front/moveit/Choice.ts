/** One list of the panel: the names the robot has (srf_moveit/…) and the chosen one */
export class Choice {
  names: string[];
  value: string;

  constructor(...names: string[]) {
    this.names = names;
    this.value = names[0];
  }

  /** names of the robot, with commas between them. The chosen one stays when it is among them */
  take(list: string) {
    const names = String(list || '').split(',').filter(Boolean);
    if (!names.length) return;
    this.names = names;
    if (!names.includes(this.value)) this.value = names[0];
  }
}
