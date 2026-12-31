/** What is drawn on the mission map: switched off by a press on the legend, kept in the address (mission_layers=-cell,… = off) */
export class Layers {
  constructor(private readonly router: SrfViz.Host['router'], private readonly changed: (layer: string, on: boolean) => void) {}

  private off() { return this.router.getSearchParams().getAll('mission_layers'); }

  readonly on = (layer: string) => !this.off().includes(`-${layer}`);

  turn(layer: string, on: boolean) {
    this.router.replaceUpsertSearchParam({ mission_layers: [...this.off().filter((item) => item !== `-${layer}`), ...(on ? [] : [`-${layer}`])] });
    this.changed(layer, on);
  }

  /** 결과를 보여 줄 때 꺼 둔 층을 켠다 */
  show(...layers: string[]) { for (const layer of layers) this.turn(layer, true); }
}
