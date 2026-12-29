#!/usr/bin/env python3
"""벨트 위 캔 · 페트병 검출기의 합성 데이터: 그림 (JPEG) + 정답 (labels.jsonl).

  make.py config/data.yaml --urdf arm.urdf --package openarm_description=DIR           → <out>/{train,val,test,test_new}/{images/, labels.jsonl} + sample_<묶음>.jpg
  make.py config/data.yaml --urdf … --package … --out DIR --count 24                   묶음마다 24 장만

멈췄다 다시 부르면 남은 것만 만든다. 묶음이 끝날 때마다 정답을 검사한다.
"""
import argparse
from pathlib import Path

from belt_pictures import BeltPictures


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("config", type=Path)
    parser.add_argument("--urdf", type=Path, required=True, help="OpenArm v1 (visuals as STL)")
    parser.add_argument("--package", action="append", default=[], metavar="NAME=DIR", help="where package:// in the URDF points")
    parser.add_argument("--out", type=Path, help="instead of out in the config")
    parser.add_argument("--count", type=int, help="only this many per split")
    args = parser.parse_args()
    robot = ["--urdf", str(args.urdf), *(x for one in args.package for x in ("--package", one))]
    BeltPictures(args.config, robot, args.out, args.count).make()


if __name__ == "__main__":
    main()
