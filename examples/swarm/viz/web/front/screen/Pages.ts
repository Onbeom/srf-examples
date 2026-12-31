export const PAGES = ['orders', 'mine', 'draw', 'log', 'fleet'] as const;
type Page = typeof PAGES[number];

/** 오른쪽 판의 쪽 넘기기. 좁으면 드론 상태도 판의 한 쪽이 된다 */
export class Pages {
  readonly press: Record<string, () => void> = Object.fromEntries(PAGES.map((name) => [`page-${name}`, () => this.open(name)]));
  private readonly left: HTMLElement;
  private small = false;

  constructor(private readonly root: HTMLElement) {
    this.left = this.find('.sw-left');
    new ResizeObserver(([{ contentRect: r }]) => {
      if (!r.width) return;
      root.classList.toggle('lying', r.width > r.height * 1.3);
      if (this.small !== (r.width < 900)) this.fold();
    }).observe(root);
    this.open('orders');
  }

  open(open: Page) {
    const pages: Record<Page, HTMLElement> = { orders: this.find('.control'), mine: this.find('.drawing-page'), draw: this.find('.show-page'), log: this.find('.log-page'), fleet: this.left };
    for (const name of PAGES) {
      if (name !== 'fleet' || this.small) pages[name].hidden = name !== open;
      this.find(`[data-press="page-${name}"]`).classList.toggle('on', name === open);
    }
    this.root.classList.toggle('show', open === 'draw');
  }

  private find(selector: string) { return this.root.querySelector<HTMLElement>(selector)!; }
  private fold() {
    this.small = !this.small; this.root.classList.toggle('small', this.small);
    if (this.small) this.find('.sw-right').append(this.left); else this.left.hidden = false, this.find('.sw-mid').before(this.left);
    this.open('orders');
  }
}
