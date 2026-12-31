const STOPS = ['stop', 'stop-all'];

/** 누르고 있는 단추: 그동안 정지하거나 화면을 떠나면, 손을 뗄 때의 click 은 없던 일이다. 정지 단추만은 언제나 듣는다 */
export class HeldButtons {
  private readonly held = new Map<number, HTMLElement>();
  private readonly dropped = new Set<HTMLElement>();

  constructor(root: HTMLElement) {
    root.addEventListener('pointerdown', (e) => {
      const button = (e.target as HTMLElement).closest<HTMLElement>('[data-press]');
      if (button) this.held.set(e.pointerId, button), this.dropped.delete(button);
    }, true);
    for (const name of ['pointerup', 'pointercancel'] as const) root.ownerDocument.addEventListener(name, (e) => { this.held.delete(e.pointerId); }, true);
  }
  letGo() { for (const button of this.held.values()) this.dropped.add(button); }
  /** 이 click 을 들을까. detail 0 = 손이 아니라 Enter 다 */
  hears(button: HTMLElement, { detail }: MouseEvent) { return !detail || !this.dropped.delete(button) || STOPS.includes(button.dataset.press!); }
}
