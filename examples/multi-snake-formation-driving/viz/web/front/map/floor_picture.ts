import type { LabMap } from '../types.ts';

/** The cells of the map as a picture, a pixel for each */
export function floorPicture(document: Document, map: LabMap): HTMLCanvasElement {
  const floor = document.createElement('canvas');
  floor.width = map.width;
  floor.height = map.height;
  const context = floor.getContext('2d')!, image = context.createImageData(map.width, map.height);
  let cell = 0;
  for (let i = 0; i < map.cells.length; i += 2) {
    const [r, g, b] = map.cells[i] < 0 ? [18, 24, 33] : map.cells[i] > 50 ? [196, 208, 224] : [36, 46, 61];
    for (let n = map.cells[i + 1]; n > 0; --n, ++cell) {
      const at = ((map.height - 1 - Math.floor(cell / map.width)) * map.width + (cell % map.width)) * 4;
      image.data[at] = r; image.data[at + 1] = g; image.data[at + 2] = b; image.data[at + 3] = 255;
    }
  }
  context.putImageData(image, 0, 0);
  return floor;
}
