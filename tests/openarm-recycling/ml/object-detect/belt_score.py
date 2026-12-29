"""벨트 검출기의 채점. 대표 숫자는 통이 있는 것 (집는 것) 만."""
import numpy as np

from detector import box_iou  # rl_recycling/object-detector-server (cfg 가 자리를 알려 준다)
from srf_gym.detect.answers import Answers
from srf_gym.detect.score import match, mean_ap, summary

PICKED = ("metal", "paper", "carton", "plastic", "film")


def overlap(row, f):
    return box_iou(f["box"], row["box"])


def without_hidden(row, f):
    """정답에서 뺀 (너무 가려진) 것을 찾은 답은 뺀다: 헛것으로 세지 않는다"""
    if not len(row["hidden"]) or not len(f["box"]):
        return f
    hidden = box_iou(f["box"], row["hidden"]).max(1)
    keep = ~((hidden >= 0.5) & (hidden > overlap(row, f).max(1, initial=0)))
    return {k: v[keep] for k, v in f.items()}


class BeltScore:
    """rows: labels.load 의 정답 · found: 낮은 문턱의 답 · served: 서버가 내는 답"""

    def __init__(self, rows, found, served, classes):
        self.rows, self.classes = rows, classes
        self.found, self.served = ([without_hidden(row, f) for row, f in zip(rows, side)] for side in (found, served))
        self.picked = [c for c, name in enumerate(classes) if name in PICKED]

    def ap(self):
        """→ {"truths", "box", "classes", "picked": {"mAP50", "mAP50-95"}}"""
        out = summary(*mean_ap(self.rows, self.found, len(self.classes), lambda row, f: {"box": overlap(row, f)}), self.classes)
        mine = [out["classes"][name] for name in PICKED if name in out["classes"]]
        return out | {"picked": {f"m{k}": float(np.mean([v[k] for v in mine])) if mine else 0.0 for k in ("AP50", "AP50-95")}}

    def at(self, threshold, name=None):
        """이 문턱에서 집는 것 (name: 그 종류만) 의 정밀도 · 재현율: 캔을 플라스틱이라 하면 둘 다 틀린 것이다. 집지 않는 것 (유리 · 스티로폼 · other) 을 집는 것이라 해도 헛것이다"""
        kinds = self.picked if name is None else [self.classes.index(name)]

        def only(things):
            keep = np.isin(things["cls"], kinds) & (things["score"] >= threshold if "score" in things else True)
            return things | {k: v[keep] for k, v in things.items() if isinstance(v, np.ndarray) and k != "hidden"}
        return Answers([only(r) for r in self.rows], [only(f) for f in self.served], overlap)

    def taken_for(self, threshold, keep=lambda row: np.ones(len(row["cls"]), bool)):
        """정답의 종류마다, 무엇이라 했나의 수 → {종류: {종류 …, "missed"}}. keep(row): 셀 정답"""
        out = {name: dict.fromkeys([*self.classes, "missed"], 0) for name in self.classes}
        for row, f in zip(self.rows, self.served):
            sure = f["score"] >= threshold
            got = match(overlap(row, f)[sure], 0.5)
            for j in np.flatnonzero(keep(row)):
                c = row["cls"][j]
                said = np.flatnonzero(got == j)
                out[self.classes[c]][self.classes[f["cls"][sure][said[0]]] if len(said) else "missed"] += 1
        return out

    def part(self, keep):
        """keep(row) 인 장만"""
        use = [i for i, row in enumerate(self.rows) if keep(row)]
        return BeltScore(*([side[i] for i in use] for side in (self.rows, self.found, self.served)), self.classes)
