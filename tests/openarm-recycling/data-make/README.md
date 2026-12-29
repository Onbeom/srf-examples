English · [한국어](README_KO.md)

# data-make — training pictures for the belt detector

Draws the belt of the recycling plant as the cameras of an OpenArm robot see it, with the answers: which things are cans, PET bottles or something else, where they are, and which way they lie. Training is in [../ml/object-detect](../ml/object-detect).

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build -j
python make.py config/data.yaml --urdf arm.urdf --package openarm_description=DIR                      # all of it. If it stopped, call it again and it goes on from there
python make.py config/data.yaml --urdf arm.urdf --package openarm_description=DIR --out /tmp/d --count 24   # 24 pictures of each set, to look at
ctest --test-dir build && python -m unittest discover -s tests
```

The URDF and the meshes of the arm are not in this repository: they come from the ROS 2 package `openarm_description`. The URDF is one arm robot with both hands and its cameras. Python needs numpy, opencv, pillow and PyYAML.

What comes out: `out/v1/<set>/{images/*.jpg, labels.jsonl}` and `sample_<set>.jpg` with the answers drawn in. It is not put in git.

| Set | Pictures | What it asks |
|---|---|---|
| `train` · `val` | 40 000 · 2 000 | to learn from · to pick the best epoch |
| `test` | 3 000 | new scenes with the same kinds of things |
| `test_new` | 1 000 | shapes and prints that are in no other set ([config/objects/new](config/objects/new)) |

The sets have different seeds, and `make.py` stops if they overlap or if an item file or print of `test_new` is also used in `train`. The cans of `test_new` are new in print, lid and dents; their sizes are within what `train` covers. The bottles and the other things are new in shape too.

| File | What it does |
|---|---|
| `config/data.yaml` | All numbers: how many, items, belt, light, cameras, robot, lens, JPEG |
| `src/items` · `src/scene` | Makes one item (size, print, color, crushed) · drops the items on the belt with physics |
| `src/robot` · `src/camera` | Poses the two arms · aims one of the three cameras and draws |
| `src/output` | Writes the picture and its line in `labels.jsonl` |
| `belt_pictures.py` · `label_check.py` · `sheet.py` | Calls the generator for each piece · checks every label · draws the sample sheet. Splitting the work and the camera look are in `srf_gym.synthetic` |

- **Cameras**: 60 % chest (D455), 20 % each wrist (D405). The stand height is drawn between 0.42 and 0.62 m for every scene, and the chest camera tilts with it. The height is in the label (`scene.raised`, m above 0.42).
- **A third of the items are crushed.** That is not a class, only a field of the label.
- **A class for the rest (`other`)**: cartons, boxes, paper, cups. Without it the network would have to call them can or PET or be punished for seeing them.
- **The same seed does not give the same bytes twice.** The random choices are the same, but a tumbling item can come to rest elsewhere: most did not move, the largest difference seen was 33 mm. The cause is not known. Each label is right for its own picture, since both come from the same moment. To compare two networks, keep the test set, do not make it again.

Speed on a laptop (RTX 5060 Laptop, 24 threads): 38 pictures a second with 12 generators, 1.3 GB of GPU memory.

Not there: people's hands, liquid in bottles, wet or dirty belts, glass, items larger than about 25 cm.
