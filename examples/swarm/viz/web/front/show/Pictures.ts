import { DRAWINGS, type Picture } from './drawings.ts';
import { H, W } from './size.ts';

/** 그림을 만드는 곳: 갖춰 둔 그림, 글자, 그림 파일 */
export class Pictures {
  constructor(private readonly document: Document) {}

  blank() {
    const canvas = this.document.createElement('canvas');
    canvas.width = W; canvas.height = H;
    return canvas;
  }
  picture(name: Picture) {
    const canvas = this.blank(), c = canvas.getContext('2d')!;
    c.translate(W / 2, H / 2); c.scale(68, 68); c.lineCap = c.lineJoin = 'round';
    DRAWINGS[name](c);
    return canvas;
  }
  writing(text: string, color: string) {
    const canvas = this.blank(), c = canvas.getContext('2d')!;
    c.font = 'bold 100px system-ui'; c.textAlign = 'center'; c.textBaseline = 'middle';
    const wide = Math.max(1, c.measureText(text).width), k = Math.min(1.25, (W - 12) / wide);
    c.translate(W / 2, H / 2); c.scale(k, k); c.fillStyle = color; c.fillText(text, 0, 6);
    return canvas;
  }
  /** 그림 파일 → 그림판 크기의 canvas 가운데에 */
  async fit(source: Blob) {
    const image = await createImageBitmap(source), k = Math.min(W / image.width, H / image.height), out = this.blank();
    out.getContext('2d')!.drawImage(image, (W - image.width * k) / 2, (H - image.height * k) / 2, image.width * k, image.height * k);
    return out;
  }
  // 사진 · 그림 파일 → 드론이 그릴 것만. 바탕은 가장자리에서 이어진 비슷한 색 (투명하면 투명한 곳), 어두운 색은 불빛이 되게 밝힌다
  //   tolerance: 바탕으로 볼 색의 차이, outline: 테두리와 안쪽의 뚜렷한 선만
  // ponytail: 바탕이 한 가지 색에 가까워야 잘 된다. 복잡한 사진까지 하려면 사람 · 물체를 오려 내는 모델이 필요하다
  cut(source: HTMLCanvasElement, tolerance: number, outline: boolean) {
    const out = this.blank(), c = out.getContext('2d')!, image = source.getContext('2d')!.getImageData(0, 0, W, H), { data } = image, size = W * H;
    const box = [W, H, 0, 0];  // 그림이 있는 네모 (둘레의 빈 곳은 그림이 아니다)
    for (let i = 0; i < size; i++) if (data[4 * i + 3] > 100) { const x = i % W, y = (i / W) | 0; box[0] = Math.min(box[0], x); box[1] = Math.min(box[1], y); box[2] = Math.max(box[2], x); box[3] = Math.max(box[3], y); }
    if (box[2] <= box[0]) return out;
    const edge: number[] = [], ink = new Uint8Array(size);
    for (let x = box[0]; x <= box[2]; x++) edge.push(box[1] * W + x, box[3] * W + x);
    for (let y = box[1]; y <= box[3]; y++) edge.push(y * W + box[0], y * W + box[2]);
    const clear = edge.filter((i) => data[4 * i + 3] <= 100).length > edge.length * .3, back = [0, 1, 2].map((k) => edge.map((i) => data[4 * i + k]).sort((a, b) => a - b)[edge.length >> 1]);
    const far = (i: number, j: number[]) => Math.hypot(data[4 * i] - j[0], data[4 * i + 1] - j[1], data[4 * i + 2] - j[2]);
    for (let i = 0; i < size; i++) ink[i] = data[4 * i + 3] > 100 ? 1 : 0;
    if (!clear) {
      const queue = edge.filter((i) => far(i, back) < tolerance);
      for (const i of queue) ink[i] = 0;
      while (queue.length) { const i = queue.pop()!, x = i % W; for (const j of [x ? i - 1 : -1, x < W - 1 ? i + 1 : -1, i - W, i + W]) if (j >= 0 && j < size && ink[j] && far(j, back) < tolerance) ink[j] = 0, queue.push(j); }
    }
    const line = new Uint8Array(size);
    if (outline) for (let i = 0; i < size; i++) {
      if (!ink[i]) continue;
      const x = i % W, y = (i / W) | 0;
      let border = x < 3 || y < 3 || x > W - 4 || y > H - 4;
      for (let r = 1; r <= 3 && !border; r++) border = !ink[i - r] || !ink[i + r] || !ink[i - r * W] || !ink[i + r * W];
      if (!border) { const at = (j: number) => [data[4 * j], data[4 * j + 1], data[4 * j + 2]]; border = far(i - 2, at(i + 2)) > 110 || far(i - 2 * W, at(i + 2 * W)) > 110; }
      line[i] = border ? 1 : 0;
    }
    for (let i = 0; i < size; i++) {
      const rgb = [data[4 * i], data[4 * i + 1], data[4 * i + 2]], most = Math.max(...rgb), dark = most < 60;
      rgb.forEach((v, k) => { data[4 * i + k] = dark ? 235 : Math.min(255, v * 255 / most); });
      data[4 * i + 3] = (outline ? line : ink)[i] ? 255 : 0;
    }
    c.putImageData(image, 0, 0);
    return out;
  }
}
