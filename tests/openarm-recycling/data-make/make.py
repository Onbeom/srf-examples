#!/usr/bin/env python3
"""벨트 위 캔 · 페트병 검출기의 합성 데이터: 그림 (JPEG) + 정답 (labels.jsonl).

  make.py config/data.yaml --config ../artifacts/app.yaml                       → <out>/{train,val,test,test_new}/{images/, labels.jsonl} + sample_<묶음>.jpg
  make.py config/data.yaml --config ../artifacts/app.yaml --out DIR --count 24   묶음마다 24 장만

멈췄다 다시 부르면 남은 것만 만든다. 묶음이 끝날 때마다 정답을 검사한다.
"""
import argparse
from pathlib import Path

from belt_pictures import BeltPictures


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("settings", type=Path, help="config/data.yaml")
    parser.add_argument("--config", type=Path, required=True, help="artifacts/app.yaml of ../make-config.sh: where the robot is")
    parser.add_argument("--out", type=Path, help="instead of out in the config")
    parser.add_argument("--count", type=int, help="only this many per split")
    parser.add_argument("--jobs", type=int, help="generators at the same time, instead of jobs in the config (0.5 GB of GPU memory each)")
    args = parser.parse_args()
    BeltPictures(args.settings, args.config, args.out, args.count, args.jobs).make()


if __name__ == "__main__":
    main()
