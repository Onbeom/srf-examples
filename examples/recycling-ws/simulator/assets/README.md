# Simulator texture photos

## Goal

Make items, floor, walls and boxes seen by the simulator camera (wrist RealSense) look like the real photos.
That way, training data built from simulator images (detector · VLM · VLA) also works on real camera images.
So every visible surface is textured with an image cropped from a photo we took ourselves.

## How they are loaded

- The items, the maze wall and the carpet are srf-simulator built-in objects and textures (`CocaColaCan`,
  `PokemonSodaBottle`, `EmongCarton`, `AcrylicWall`, `carpet_floor` — `libs/srf-simulator/data/textures/`, see its
  `LICENSE.md`). `make_textures.py` writes those textures there, downscaled. Only the source photos stay here.
- The rest is looked up as `photo/<folder>/<name>` and read from `simulator/assets/photos/<folder>/<name>.png`
  (CMake passes the folder location as `SRF_RECYCLING_WS_PHOTO_DIR` — `CMakeLists.txt`).
- If a file is missing, a pink 8×8 image is used. The simulator still runs, but the surface shows pink so it is noticed right away.
- The photos are committed to the repo.

## Folders and where they are used

| Folder | Output | Used for | Source |
|---|---|---|---|
| `coca-cola-250ml` | srf-simulator `coca_cola_250ml_wrap.jpg` (full wrap) | `CocaColaCan` — cans in `simulator/world/items.cpp` | `orig_front.jpg` `orig_back.jpg` |
| `pokemon-monsterball-soda-220ml` | srf-simulator `pokemon_soda_220ml_wrap.png`, `pokemon_soda_220ml_bare_wrap.png` | `PokemonSodaBottle` — PET bottles in `items.cpp` | `orig_front.jpg` `orig_back.jpg` `orig_bare.jpg` |
| `namyang-chocoemong-190ml` | srf-simulator `choco_emong_190ml_front.jpg`, `_side.jpg` | `EmongCarton` (choco) — cartons in `items.cpp` | `orig_front.jpg` `orig_side.jpg` |
| `namyang-malchaemong-190ml` | srf-simulator `matcha_emong_190ml_front.jpg`, `_side.jpg` | `EmongCarton` (matcha) | `orig_front.jpg` `orig_side.jpg` |
| `carpet-floor` | srf-simulator `carpet_floor.jpg` | Carpet floor (repeats every 0.6 m, darkened to match the real one) — `simulator/world/facility.cpp`, multi-control-ws arena | `orig.jpg` |
| `acrylic-wall` | srf-simulator `acrylic_wall.jpg` | `AcrylicWall` — maze wall panels in `facility.cpp`, multi-control-ws arena walls | `orig.jpg` (`orig_with_floor.jpg` is reference only) |
| `cardboard-obstacle` | `big` (wide face) `side` (narrow face) `plain` (top and bottom) | Cardboard box obstacles — `add_obstacle_instances()` in `simulator/world/recycling_world.cpp` | `orig_big.jpg` `orig_side.jpg` |
| `apriltag-36h11` | `tag30` `tag31` `tag32` | AprilTags on the inner back wall of the bins (5.7 cm per side) — `facility.cpp` | None (tag36h11 images used as-is) |
| `bin` | None | Unused. Bins are plain white boxes in code (`BinSpec` in `recycling_world.hpp`) | `orig.jpg` `orig_tag.jpg` (real-object reference) |

AprilTag IDs: 30 = can, 31 = PET, 32 = paper bin (`RecyclingLayout::tags` in `simulator/world/recycling_world.hpp`).

## Building the textures

```
tools/.venv/bin/python simulator/assets/make_textures.py
```

`simulator/assets/make_textures.py` crops the source photos (`orig*.jpg`) into the files in the table above.

- Crop regions are written as fractions of the photo size `(x0, y0, x1, y1)`. When photos are retaken, only those fractions change.
- Cans · PET bottles: a front photo of a round (pentagonal) body looks compressed at the edges. So the horizontal axis is unrolled by angle (asin) and the front and back photos are joined into one full wrap.
- PET bottles: the bottle body must be transparent so the label and drink behind show through. So bright, colorless areas (where the white paper behind shows through) get partial alpha, and the colored, printed label stays opaque (`clear_alpha`).
- Milk cartons: there is no back photo, so the back face reuses the front photo and the left face reuses the side photo.
- This script does not generate the AprilTag images.

## Adding a new item or surface

1. Put photos in `photos/<new folder>/orig*.jpg`.
2. Add a crop line to `make_textures.py` to produce the `.png`.
3. Reference it in code with `textured("photo/<new folder>/<name>")` (or `tex(...)` in `facility.cpp`).
