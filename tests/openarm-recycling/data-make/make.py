#!/usr/bin/env python3
"""벨트 위 캔 · 페트병 검출기의 합성 데이터: 그림 (JPEG) + 정답 (labels.jsonl).

  make.py config/data.yaml --urdf arm.urdf --package openarm_description=DIR           → <out>/{train,val,test}/{images/, labels.jsonl} + sample.jpg
  make.py config/data.yaml --urdf … --package … --out DIR --count 24                   묶음마다 24 장만

조각 (chunk) 마다 생성기 (build/data_make) 가 PNG 로 그리고, 렌즈 · 센서 · 압축을 입혀 JPEG 로 바꾼다.
끝난 조각은 <out>/<묶음>/part/*.jsonl 로 남아, 멈췄다 다시 부르면 남은 것만 만든다. 끝나면 정답을 검사한다.
"""
import argparse
import json
import math
import shutil
import subprocess
import sys
import time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import cv2
import numpy as np
import yaml
from PIL import Image

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parents[1] / "rl_recycling/data-make"))
from make import photo, seeds  # noqa: E402

COLORS = {"can": (0, 200, 255), "pet": (255, 160, 0), "other": (200, 200, 200)}  # BGR


class DataSet:
    """설정 하나 → 그림 묶음 폴더"""

    def __init__(self, config_path, out, robot, count=None):
        self.path, self.text = config_path, config_path.read_text(encoding="utf-8")
        self.config = yaml.safe_load(self.text)
        self.out = out or (config_path.parent / self.config["out"]).resolve()
        self.robot = robot  # 생성기에 그대로 넘길 URDF · 메시의 인자
        self.count = {split: count or n for split, n in self.config["count"].items()}
        self.seeds = seeds(self.config, count)
        used = self.out / "data.yaml"
        if used.exists() and used.read_text(encoding="utf-8") != self.text:
            sys.exit(f"{self.out} was made with other settings: use a new folder")
        self.out.mkdir(parents=True, exist_ok=True)
        used.write_text(self.text, encoding="utf-8")

    def make(self):
        for split, count in self.count.items():
            folder, chunk = self.out / split, self.config["chunk"]
            (folder / "images").mkdir(parents=True, exist_ok=True)
            (folder / "part").mkdir(exist_ok=True)
            with ThreadPoolExecutor(self.config["jobs"]) as pool:
                jobs = [pool.submit(self.chunk, folder, i, min(chunk, count - i * chunk), seed) for i, seed in enumerate(self.seeds[split])]
                try:
                    for n, job in enumerate(jobs, 1):
                        job.result()
                        if n % 20 == 0 or n == len(jobs):
                            print(f"[data-make] {time.strftime('%H:%M:%S')} {split} chunk {n}/{len(jobs)}", flush=True)
                except BaseException:
                    pool.shutdown(cancel_futures=True)
                    raise
            parts = [folder / "part" / f"{i:05d}.jsonl" for i in range(len(jobs))]
            (folder / "labels.jsonl").write_text("".join(p.read_text(encoding="utf-8") for p in parts), encoding="utf-8")
            labels = read(folder)
            broken = [f"{x['image']}: {why}" for x in labels for why in faults(x, folder)]
            if broken or len(labels) != count:
                raise RuntimeError(f"{split}: {len(labels)} of {count} pictures, {len(broken)} broken labels: {broken[:5]}")
            print(f"[data-make] {split}: {summary(labels)} -> {folder}", flush=True)
        sheet(self.out / "train", self.out / "sample.jpg")

    def chunk(self, folder, index, count, seed):
        """조각 하나 → images/<조각>_*.jpg 와 part/<조각>.jsonl. 이미 있으면 건너뛴다"""
        part = folder / "part" / f"{index:05d}.jsonl"
        if part.exists():
            return
        if shutil.disk_usage(folder).free < self.config["keep_free_gb"] * 1e9:
            raise RuntimeError(f"less than {self.config['keep_free_gb']} GB of disk left. What is made stays in {folder}")
        raw = folder / "part" / f"{index:05d}.raw"
        shutil.rmtree(raw, ignore_errors=True)
        done = subprocess.run([HERE / "build/data_make", self.path, *self.robot, "--out", raw, "--count", str(count), "--seed", str(seed)], capture_output=True, text=True)
        if done.returncode:
            raise RuntimeError(f"data_make (seed {seed}): {done.stderr[-2000:]}")
        lines = []
        for label in read(raw):
            with Image.open(raw / label["image"]) as image:
                data, label["jpeg_quality"] = photo(np.asarray(image.convert("RGB")), self.config["photo"], np.random.default_rng([seed, len(lines)]))
            label["image"] = f"images/{index:05d}_{Path(label['image']).stem}.jpg"
            (folder / label["image"]).write_bytes(data)
            lines.append(json.dumps(label, ensure_ascii=False) + "\n")
        shutil.rmtree(raw)
        part.with_suffix(".tmp").write_text("".join(lines), encoding="utf-8")
        part.with_suffix(".tmp").rename(part)


def read(folder):
    return [json.loads(line) for line in (folder / "labels.jsonl").read_text(encoding="utf-8").splitlines()]


def faults(label, folder):
    """정답 한 줄에서 틀린 것들의 까닭"""
    out, (w, h) = [], (label["width"], label["height"])
    try:
        with Image.open(folder / label["image"]) as image:
            if image.size != (w, h):
                out.append(f"the picture is {image.size}")
    except OSError as error:
        out.append(str(error))
    for o in label["objects"]:
        x0, y0, x1, y1 = o["bbox"]
        if o["variant"] not in COLORS:
            out.append(f"class {o['variant']}")
        if not (0 <= x0 < x1 <= w and 0 <= y0 < y1 <= h):
            out.append(f"box {o['bbox']}")
        if not 0 <= o["visible_ratio"] <= 1:  # 한두 화소만 보이면 0 으로 줄어든다
            out.append(f"visible_ratio {o['visible_ratio']}")
        if o["axis_deg"] is not None and (o["variant"] == "other" or not o["lying"] or not -90 <= o["axis_deg"] <= 90):
            out.append(f"axis_deg {o['axis_deg']} of {o['variant']}")
    return out


def summary(labels):
    things = [o for x in labels for o in x["objects"] if o["visible"] and o["visible_ratio"] >= 0.3]
    cameras = {name: sum(x["camera"]["name"] == name for x in labels) for name in sorted({x["camera"]["name"] for x in labels})}
    kinds = {kind: sum(o["variant"] == kind for o in things) for kind in COLORS}
    return f"{len(labels)} pictures {cameras}, objects {kinds}, crushed {sum(o['crushed'] for o in things)}, empty {sum(not x['objects'] for x in labels)}"


def sheet(folder, path, columns=4, count=24):
    """앞의 그림들에 정답을 그린 격자: 노랑 캔 · 파랑 페트 · 회색 나머지, 선 = 긴 축, 가는 상자 = 30 % 도 안 보여 가르치지 않는 것"""
    labels = read(folder)[:count]
    out = np.zeros((-(-len(labels) // columns) * 360, columns * 640, 3), np.uint8)
    for k, label in enumerate(labels):
        image = cv2.imread(str(folder / label["image"]))
        for o in label["objects"]:
            (x0, y0, x1, y1), color, taught = o["bbox"], COLORS[o["variant"]], o["visible"] and o["visible_ratio"] >= 0.3
            cv2.rectangle(image, (x0, y0), (x1, y1), color, 2 if taught else 1)
            if taught:
                cv2.putText(image, f"{o['variant']}{' crushed' if o['crushed'] else ''} {o['visible_ratio']:.2f}", (x0 + 2, max(y0 - 4, 12)), cv2.FONT_HERSHEY_SIMPLEX, 0.45, color, 1, cv2.LINE_AA)
            if taught and o["axis_deg"] is not None:
                a, c = math.radians(o["axis_deg"]), np.array([(x0 + x1) / 2, (y0 + y1) / 2])
                d = 0.4 * max(x1 - x0, y1 - y0) * np.array([math.cos(a), math.sin(a)])
                cv2.line(image, tuple((c - d).astype(int).tolist()), tuple((c + d).astype(int).tolist()), (0, 0, 255), 2, cv2.LINE_AA)
        cv2.putText(image, f"{k + 1} {label['camera']['name']}", (6, 352), cv2.FONT_HERSHEY_SIMPLEX, 0.6, (0, 255, 0), 2, cv2.LINE_AA)
        out[k // columns * 360:k // columns * 360 + 360, k % columns * 640:k % columns * 640 + 640] = image
    cv2.imwrite(str(path), out, [cv2.IMWRITE_JPEG_QUALITY, 88])


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("config", type=Path)
    parser.add_argument("--urdf", type=Path, required=True, help="OpenArm v1 (visuals as STL)")
    parser.add_argument("--package", action="append", default=[], metavar="NAME=DIR", help="where package:// in the URDF points")
    parser.add_argument("--out", type=Path, help="instead of out in the config")
    parser.add_argument("--count", type=int, help="only this many per split")
    args = parser.parse_args()
    robot = ["--urdf", str(args.urdf), *(x for one in args.package for x in ("--package", one))]
    DataSet(args.config, args.out, robot, args.count).make()


if __name__ == "__main__":
    main()
