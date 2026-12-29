import subprocess
import sys
from pathlib import Path

import yaml

HERE = Path(__file__).resolve().parent
sys.path.append(str(HERE.parents[2] / "libs/srf-gym"))
from srf_gym.synthetic.picture_set import PictureSet  # noqa: E402

from label_check import faults, summary  # noqa: E402
from sheet import draw_sheet  # noqa: E402


class BeltPictures(PictureSet):
    """벨트의 그림 묶음. robot: 생성기에 그대로 넘길 URDF · 메시의 인자"""

    def __init__(self, config_path, robot, out=None, count=None):
        super().__init__(config_path, out, count)
        items = self.config["items"]
        for split in self.apart():
            theirs = {one for files in items[split]["files"].values() for one in files}
            seen = {one for kind in items["kinds"].values() for one in kind["files"]} & theirs
            if isinstance(items["prints"], list):
                seen |= set(items["prints"]) & set(items[split]["prints"])
            seen |= self.not_avoided(theirs)
            if seen:
                sys.exit(f"items/{split}: also used in train: {', '.join(sorted(seen))}")
        self.robot = robot

    def not_avoided(self, files):
        """지어낸 모양이 똑같이 나올 수 있는 물건 파일: 멀쩡한 캔 · 병 · 네모 팩인데 그 크기가 shapes 의 avoid 에 없다"""
        shapes, out = self.config["items"].get("shapes", {}), set()
        for one in files:
            shape = next((s for s, start in (("can", "can_"), ("bottle", "bottle_"), ("pack", "brick_")) if Path(one).name.startswith(start)), None)
            if shape not in shapes or "crushed" in one:
                continue
            solid = yaml.safe_load((self.path.parent / one).read_text(encoding="utf-8"))["parts"]["solid"]
            size = [2 * solid["radius"], solid["height"]] if solid["shape"] == "cylinder" else [solid["size"][0], solid["size"][2]]
            if not any(max(abs(a - b) for a, b in zip(size, known)) < 1e-6 for known in shapes[shape]["avoid"]):
                out.add(one)
        return out

    def apart(self):
        """제 물건을 따로 가진 묶음들 (설정의 items 에 그 이름의 칸이 있다)"""
        return [split for split in self.count if split in self.config["items"]]

    def draw(self, split, raw, count, seed):
        items = ["--items", split] if split in self.apart() else []
        done = subprocess.run([HERE / "build/data_make", self.path, *self.robot, *items, "--out", raw, "--count", str(count), "--seed", str(seed)], capture_output=True, text=True)
        if done.returncode:
            raise RuntimeError(f"data_make (seed {seed}): {done.stderr[-2000:]}")

    def grain(self, label):
        return [label["scene"]["seed"], int(Path(label["image"]).stem)]  # 한 장면의 여러 장이 같은 잡음을 갖지 않게

    def finished(self, folder, labels):
        broken = [f"{x['image']}: {why}" for x in labels for why in faults(x, folder)]
        if broken:
            raise RuntimeError(f"{folder}: {len(broken)} broken labels: {broken[:5]}")
        print(f"[data-make] {folder.name}: {summary(labels)}", flush=True)
        draw_sheet(folder, labels[:24], self.out / f"sample_{folder.name}.jpg")
