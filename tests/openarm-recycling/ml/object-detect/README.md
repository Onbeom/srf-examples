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

mAP50 of can and PET. P / R = precision / recall at threshold 0.4. Everything but the photos is drawn by the simulator.

| Set | Pictures / scenes | v1 | v2 |
|---|---|---|---|
| `test_new`: items never seen | 1000 / 250 | 0.776 | **0.893** |
| - chest / wrists | 624 / 376 pictures | 0.799 / 0.717 | 0.916 / 0.833 |
| - can P / R | | 0.83 / 0.57 | 0.81 / 0.79 |
| - PET P / R | | 0.68 / 0.86 | 0.84 / 0.91 |
| New scenes, made-up items | 2000 / 500 | 0.753 | 0.903 |
| New scenes, the items of v1 | 3000 / 750 | 0.953 | 0.928 |
| Real photos from the wrist of another robot | 64 (32 cans, 23 bottles) | 0.454 | 0.534 |

- **Not good enough for the real belt yet.** On the photos 58 % of what v2 calls can or PET at 0.4 is wrong. With so few photos the step from v1 to v2 there can be chance (90 % range of the difference: -0.03 to +0.19). There are no photos of the belt itself.
- **Epoch**: chosen on items that are in no training set (20 of 30 for v2), never on the photos. More epochs did not help the photos.
- **Threshold**: 0.4 to look, 0.55 to grip (precision 0.89, recall 0.80 on `test_new`; picked on that same set, so a little flattering).
- **Weak**: things more than half hidden or cut by the edge, things smaller than 32 x 32 pixels, crushed cans, flat walls taken for PET in the photos.
- The pictures of v1 and v2 showed an older line: both robots on one side, other bins, a frame that was always blue and one finger drawn beside its place.

## What changed for v3

- Things that are hidden or cut to less than 0.3 are neither taught nor called background.
- While learning, every picture gets another zoom, brightness, colour, blur and noise, and patches that cover parts of it (`cfg.py`). v2 learned without them.
- Walls, floor and frame change their colours; nearly black pictures are gone. Brightness alone is not what is wrong with the photos: making them as dark as the pictures of v2 made its score worse (0.46 to 0.35 on 40 photos), brighter ones changed little (0.50).
