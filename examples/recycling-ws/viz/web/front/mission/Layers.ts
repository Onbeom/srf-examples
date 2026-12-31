const KEY = 'mission_marker.hidden_layers';

/** What is drawn on the mission map: switched off by a press on the legend, kept in this browser */
export class Layers {
  private readonly off: Set<string>;

  constructor(private readonly storage: Storage, private readonly changed: (layer: string, on: boolean) => void) { this.off = new Set<string>(JSON.parse(storage.getItem(KEY) || '[]')); }

  readonly on = (layer: string) => !this.off.has(layer);

  turn(layer: string, on: boolean) {
    if (on) this.off.delete(layer);
    else this.off.add(layer);
    this.storage.setItem(KEY, JSON.stringify([...this.off]));
    this.changed(layer, on);
  }

  /** 결과를 보여 줄 때 꺼 둔 층을 켠다 */
  show(...layers: string[]) { for (const layer of layers) this.turn(layer, true); }
}
