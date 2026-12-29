English · [한국어](README_KO.md)

# object-detect — finds cans and PET bottles on the belt

Our own network, taught from nothing by us with the pictures of [../../data-make](../../data-make). The network, the training loop and the scores are in `srf_gym.detect` (libs/srf-gym); this folder holds what belongs to the belt: classes, labels, settings, report. It says `can`, `pet` or `other` (leave it), a box, a score and the long axis for the hand.

```bash
python train.py --run runs/v3 data=../../data-make/out/v3 name=belt_v3     # again with the same --run goes on after a stop
python evaluate.py runs/v3/models/belt_v3 data=../../data-make/out/v3 --sets test test_new
python report.py runs/v3 --beside runs/v2                                  # one HTML page; both scored on the same sets
python -m unittest test_detect
```

A model is a folder with `detector.onnx` and `classes.json`. The object-detector-server reads it as it is.

## Scores

mAP50 of can and PET. P / R = precision / recall at threshold 0.4. Everything but the photos is drawn by the simulator. All three networks were scored on the same pictures.

| Set | Pictures / scenes | v1 | v2 | v3 |
|---|---|---|---|---|
| `v3/test_new`: items never seen, the line as it is built now | 1000 / 250 | 0.698 | 0.856 | **0.894** |
| - chest / wrists | 591 / 409 pictures | 0.759 / 0.584 | 0.898 / 0.762 | 0.920 / 0.835 |
| - can P / R | | 0.76 / 0.53 | 0.75 / 0.83 | 0.80 / 0.84 |
| - PET P / R | | 0.55 / 0.81 | 0.75 / 0.86 | 0.86 / 0.87 |
| `v3/test`: new scenes, made-up items | 2000 / 500 | 0.681 | 0.881 | 0.919 |
| `test_new` of the older line | 1000 / 250 | 0.777 | 0.893 | 0.861 |
| Real photos from the wrist of another robot | 64 (32 cans, 23 bottles) | 0.45 | 0.53 | 0.46 |

- **Good in the simulator, not good enough for the real belt.** On the photos v3 is not better than v2 (90 % range of the difference: -0.17 to +0.03). It says can or PET on empty wall or floor less often (10 times instead of 34), but it also finds less (45 % instead of 62 %) and calls 11 of 23 bottles a can. There are no photos of the belt itself.
- **What is missing is most likely real pictures.** As a yardstick RF-DETR Small, which starts from weights others learned on real photos, was taught with the same pictures as v2: 0.95 on these photos after 4 epochs, 0.96 on the older `test_new`. It is another kind of network too; the two reasons were not tested apart. It is not used in the product.
- The photos are few and helped to choose the ranges in `cfg.py`, so for v3 they are not an independent check.
- **Epoch**: the best on `val`, whose items are in no training set (30 of 30 for v3, 20 for v2), never on the photos.
- **Threshold**: 0.4 to look, 0.55 to grip (v3: precision 0.90, recall 0.78 on `v3/test_new`; picked on that same set, so a little flattering).
- **Weak**: things more than half hidden or cut by the edge, bags and cups taken for cans (81 of 447 `other` in full view).

## How v3 learns

- Things that are hidden or cut to less than 0.3 are neither taught nor called background.
- Every picture gets another zoom, brightness, colour, blur and noise, and patches that cover parts of it (`cfg.py`). v1 and v2 learned without them.
- The pictures show the line as it is built now, with walls, floor and frame in changing colours. Those of v1 and v2 showed an older line with one finger drawn beside its place.
- Brightness alone is not what is wrong with the photos: v2 got worse when they were made as dark as its pictures (0.46 to 0.35 on 40 photos), and brighter ones changed little (0.50).
