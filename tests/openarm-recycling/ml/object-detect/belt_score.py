"""벨트 검출기의 채점. 대표 숫자는 집는 것 (can · pet) 만."""
import numpy as np

from detector import box_iou  # rl_recycling/object-detector-server (cfg 가 자리를 알려 준다)
from srf_gym.detect.answers import Answers
from srf_gym.detect.score import mean_ap, summary

PICKED = ("can", "pet")


def overlap(row, f):
    return box_iou(f["box"], row["box"])


class BeltScore:
    """rows: labels.load 의 정답 · found: 낮은 문턱의 답 · served: 서버가 내는 답"""

    def __init__(self, rows, found, served, classes):
        self.rows, self.found, self.served, self.classes = rows, found, served, classes
        self.picked = [c for c, name in enumerate(classes) if name in PICKED]

    def ap(self):
        """→ {"truths", "box", "classes", "picked": {"mAP50", "mAP50-95"}}"""
        out = summary(*mean_ap(self.rows, self.found, len(self.classes), lambda row, f: {"box": overlap(row, f)}), self.classes)
        mine = [out["classes"][name] for name in PICKED if name in out["classes"]]
        return out | {"picked": {f"m{k}": float(np.mean([v[k] for v in mine])) if mine else 0.0 for k in ("AP50", "AP50-95")}}

    def at(self, threshold):
        """이 문턱에서 집는 것의 정밀도 · 재현율: 캔을 페트라 하면 둘 다 틀린 것이다. 다른 것 (other) 을 집는 것이라 해도 헛것이다"""
        def only(things):
            keep = np.isin(things["cls"], self.picked) & (things["score"] >= threshold if "score" in things else True)
            return things | {k: v[keep] for k, v in things.items() if isinstance(v, np.ndarray)}
        return Answers([only(r) for r in self.rows], [only(f) for f in self.served], overlap)

    def part(self, keep):
        """keep(row) 인 장만"""
        use = [i for i, row in enumerate(self.rows) if keep(row)]
        return BeltScore(*([side[i] for i in use] for side in (self.rows, self.found, self.served)), self.classes)
