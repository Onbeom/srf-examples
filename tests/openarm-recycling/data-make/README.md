English · [한국어](README_KO.md)

# data-make — training pictures for the belt detector

Draws the belt of the recycling plant as the cameras of an OpenArm robot see it, with the answers: which things are cans, PET bottles or something else, where they are, and which way they lie. Training is in [../ml/object-detect](../ml/object-detect).

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build -j
python make.py config/data.yaml --config ../artifacts/app.yaml                          # all of it. If it stopped, call it again and it goes on from there
python make.py config/data.yaml --config ../artifacts/app.yaml --out /tmp/d --count 24   # 24 pictures of each set, to look at
ctest --test-dir build && python -m unittest discover -s tests
```

The URDF and the meshes of the arm are not in this repository. As for the simulator of the belt line, `../make-config.sh` writes where they are into `artifacts/app.yaml`. Python needs numpy, opencv, pillow and PyYAML.

What comes out: `out/v3/<set>/{images/*.jpg, masks/*.png, labels.jsonl}` and `sample_<set>.jpg` with the answers drawn in. A mask has the size of its picture: the value n is thing number n in `objects` (counted from 1), 0 is everything else. It is not put in git.

| Set | Pictures | What it asks |
|---|---|---|
| `train` | 40 000 | to learn from |
| `val` | 1 000 | to pick the best epoch: items that are in no other set |
| `test` | 2 000 | new scenes, items drawn by the same rules |
| `test_new` | 1 000 | an item never seen, of a kind of shape that was seen ([../configs/objects/new](../configs/objects/new)) |

The sets have different seeds, and `make.py` stops if they overlap or if an item file of `val` or `test_new` is also used in `train`. `train` draws cans, bottles and cartons of any size within a range, so `test_new` does not ask about an unknown kind of shape: its cans are cans of another size, print, lid and dents. Sizes within 3 mm of an item of `val` or `test_new` are drawn again (`avoid` in items.yaml; `make.py` stops if one is missing there). The only check that owes nothing to this generator is real photos.

`val` has its own items because a `val` made like `train` does not notice when the network only learns `train` by heart: in the first training it still rose while the score on real photos fell. The pictures of v2 were made before this `val` was, so a few cans and bottles of `train` there can be within 3 mm of its sizes.

| File | What it does |
|---|---|
| `config/data.yaml` | The numbers of this folder: how many, dropping, surfaces, light, arm poses, how far the cameras are off, sensor, JPEG |
| [`../configs`](../configs) `items.yaml` · `line.yaml` | Items, height of the belt, lenses and links of the cameras: the same files as the simulator |
| [`../simulator`](../simulator) | Items, prints, loading the world, how an item is put down, the robot as drawn, a camera on a link. The same classes (`belt_world`) the simulator of the belt line uses |
| `src/scene` | `SceneMaker` chooses a scene: takes the world of the belt line (`../configs/worlds/line.yaml`), changes its surfaces, puts a wall and things on the far side and drops the items on the belt with physics. `BeltScene` is the one moment a camera sees |
| `src/robot` · `src/camera` | Poses the two arms · aims one of the three cameras and draws |
| `src/output` | Writes the picture and its line in `labels.jsonl` |
| `belt_pictures.py` · `label_check.py` · `sheet.py` | Calls the generator for each piece · checks every label · draws the sample sheet. Splitting the work and the camera look are in `srf_gym.synthetic` |

- **Cameras**: 60 % chest (D455), 20 % each wrist (D405). One of the two robots on either side of the belt looks. The stand height is drawn between 0.42 and 0.62 m for every scene; the chest camera keeps the angle of the URDF at every height. (The pictures of v1 to v3 were made before that: 21° less far down at 0.42 m, the angle of the URDF only at 0.62 m.) The height is in the label (`scene.raised`, m above 0.42).
- **Shapes and prints are made up** for 70 % of the cans and bottles and half of the rest. The first network learned from 9 can and bottle files and 13 prints and found 99 % of the cans it knew but only 64 % of new ones in full view; most of the others it called PET. New shapes cost more than new prints.
- **All classes get their prints from the same place**, so a print says nothing about the class. No brands.
- **42 % of the cans and bottles are crushed, and most lie.** Crushed is not a class, only a field of the label.
- **A class for the rest (`other`)**: cartons, boxes, paper, cups. Without it the network would have to call them can or PET or be punished for seeing them.
- **`visible_ratio` is the visible part of the whole thing**: what something else hides and what the edge of the picture cuts off both count. In the sets v1 and v2 the edge did not count, so a sliver at the edge was a whole thing there. Below 0.3 a thing is not taught, and not called background either.
- **The belt frame, the wall and the floor change their colours** from scene to scene. In v1 and v2 the frame was always the same blue.
- **The same seed gives the same pictures** (on the same computer with the same program). It did not for v1 and v2: the physics solved contacts in the order of memory addresses, so a tumbling item could come to rest elsewhere.
- **Same camera as the belt line**: `../build/same_view` draws one moment of the simulator with the camera of the simulator and with the camera of this folder and counts the pixels that differ. Before anything is randomised there are none.

Speed on a laptop (RTX 5060 Laptop, 24 threads): 25 pictures a second with 8 generators beside a training that uses the same GPU, measured before the pictures moved to the belt line; in one and the same test the program is now about 3 % slower than it was then. Each generator takes about 0.5 GB of GPU memory: fewer beside a training (`--jobs 2`).

Not there: people's hands, liquid in bottles, wet or dirty belts, glass, items larger than about 25 cm.
