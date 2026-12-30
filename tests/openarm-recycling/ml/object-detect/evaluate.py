"""test (배운 것과 같은 물건의 새 장면) 와 test_new (배운 적 없는 물건) 로 채점한다. 모델은 ONNX 로, 서버와 같은 코드 (rl_recycling/object-detector-server/detector.py) 로 돌린다.
  evaluate.py <모델 폴더> [name=value …] [--threshold 0.4] [--sets test test_new]    → 표를 찍고 <모델 폴더>/{scores.json, misses_<묶음>.jpg}
집는 것 (belt_score.PICKED) 의 정밀도 · 재현율은 IoU 0.5 에 종류까지 같아야 맞다."""
import argparse
import json
from pathlib import Path

from PIL import Image

from cfg import BeltDetectorCfg
from belt_score import BeltScore
from detector import Detector
from labels import load
from misses import Misses

PARTS = {"all": lambda r: True, "chest": lambda r: r["camera"] == "chest", "wrists": lambda r: r["camera"] != "chest",
         "chest, stand 0.42-0.55 m": lambda r: r["camera"] == "chest" and r["raised"] < 0.4 / 3, "chest, stand 0.55-0.69 m": lambda r: r["camera"] == "chest" and 0.4 / 3 <= r["raised"] < 0.8 / 3,
         "chest, stand 0.69-0.82 m": lambda r: r["camera"] == "chest" and r["raised"] >= 0.8 / 3}

POSES = {"standing": lambda r: ~r["lying"] & ~r["crushed"], "lying": lambda r: r["lying"] & ~r["crushed"], "crushed": lambda r: r["crushed"]}


def score(cfg, split, detector, threshold, picture):
    rows, found, served = load(Path(cfg.data) / split, cfg.classes, cfg.limit), [], []
    for row in rows:
        with Image.open(row["image"]) as image:
            image = image.convert("RGB")
        found.append(detector.detect(image, threshold=0.001, top=100, every_class=True))
        served.append(detector.detect(image, threshold=0.1))
    whole, out = BeltScore(rows, found, served, cfg.classes), {}
    for name, keep in PARTS.items():
        part = whole.part(keep)
        if not part.rows:  # 앞의 몇 장만 잴 때
            continue
        out[name] = part.ap() | {"images": len(part.rows), "scenes": len({r["scene"] for r in part.rows}), "at_threshold": part.at(threshold).at_threshold(), "each": {kind: part.at(threshold, kind).at_threshold() for kind in cfg.classes}}
        s = out[name]
        print(f"{split}, {name}: {s['images']} pictures of {s['scenes']} scenes | AP50 " + " ".join(f"{k} {v['AP50']:.3f}" for k, v in s["classes"].items()) + f" | picked mAP50 {s['picked']['mAP50']:.3f} mAP50-95 {s['picked']['mAP50-95']:.3f} | at {threshold} precision {s['at_threshold']['precision']:.3f} recall {s['at_threshold']['recall']:.3f} | " + " ".join(f"{k} {v['precision']:.3f}/{v['recall'] or 0:.3f}" for k, v in s["each"].items()), flush=True)
    answers = whole.at(threshold)
    visible, crushed, truncated, area = (answers.truths(name) for name in ("visible", "crushed", "truncated", "area"))
    out["recall"] = {"whole, not crushed": answers.recall((visible >= 0.95) & ~crushed & ~truncated), "whole, crushed": answers.recall((visible >= 0.95) & crushed & ~truncated), "30-70 % visible": answers.recall(visible < 0.7),
                     "cut by the picture's edge": answers.recall(truncated), "smaller than 32x32 px": answers.recall(area < 32 ** 2)}
    out["thresholds"] = {t / 100: whole.at(t / 100).at_threshold() for t in range(20, 75, 5)}
    out["taken_for"] = whole.taken_for(threshold)
    out["taken_for_in_full_view"] = {pose: whole.taken_for(threshold, lambda r, of=of: of(r) & (r["visible"] >= 0.95) & ~r["truncated"]) for pose, of in POSES.items()}
    out["angle"] = answers.angle(whole.picked)
    print(split, json.dumps({k: out[k] for k in ("recall", "thresholds", "taken_for", "taken_for_in_full_view", "angle")}, indent=1))
    Misses(answers, cfg.classes).draw(picture)
    return out


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("model", type=Path)
    parser.add_argument("changes", nargs="*", metavar="name=value")
    parser.add_argument("--threshold", type=float, default=0.4)
    parser.add_argument("--sets", nargs="+", default=["test", "test_new"], help="folders in data")
    args = parser.parse_args()
    cfg = BeltDetectorCfg.load(args.changes)
    detector = Detector(args.model, "auto")
    scores = {split: score(cfg, split, detector, args.threshold, args.model / f"misses_{split}.jpg") for split in args.sets}
    (args.model / "scores.json").write_text(json.dumps(scores, indent=1), encoding="utf-8")


if __name__ == "__main__":
    main()
