import { setLevel } from 'srf-viz/util';

/** The lines of a panel, by the class of their value (field.ts). A panel that was not opened yet has no body: what it was told is written when it gets one */
export class Lines {
  private readonly told = new Map<string, [text: SrfViz.Said, level: string]>();

  constructor(private readonly panel: HTMLElement) {}

  tell(name: string, text: SrfViz.Said, level = '') {
    this.told.set(name, [text, level]);
    this.write(name);
  }

  /** the panel has its body now */
  draw() { for (const name of this.told.keys()) this.write(name); }

  private write(name: string) {
    const node = this.panel.querySelector<HTMLElement>(`.${name}`);
    if (node) setLevel(node, ...this.told.get(name)!);
  }
}
