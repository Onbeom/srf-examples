"""python -m unittest test_detect   (이 폴더에서, libs/srf-gym/.venv)"""
import json
import math
import tempfile
import unittest
from pathlib import Path

import numpy as np

import cfg  # noqa: F401  (srf_gym · detector 의 자리)
from belt_score import BeltScore
from labels import load

CLASSES = ["metal", "plastic", "other"]


def thing(kind, box, **over):
    return {"variant": kind, "visible": True, "visible_ratio": 1.0, "bbox": box, "axis_deg": None, "distance": 0.4, "truncated": False, "crushed": False, "lying": False} | over


class BeltTest(unittest.TestCase):
    def rows(self, *things):
        with tempfile.TemporaryDirectory() as folder:
            label = {"image": "images/a.jpg", "width": 640, "height": 360, "camera": {"name": "chest"}, "scene": {"raised": 0.1, "seed": 1}, "objects": things}
            (Path(folder) / "labels.jsonl").write_text(json.dumps(label) + "\n", encoding="utf-8")
            return load(folder, CLASSES)

    def test_hidden_things_are_not_taught(self):
        row = self.rows(thing("metal", [10, 10, 50, 50], axis_deg=30.0), thing("plastic", [60, 10, 90, 50], visible_ratio=0.2), thing("other", [100, 10, 150, 60]), thing("metal", [5, 5, 9, 9], visible=False))[0]
        self.assertEqual(row["cls"].tolist(), [0, 2])
        self.assertEqual(row["hidden"][:, 0].tolist(), [60, 5])  # 몇 화소뿐인 것도
        self.assertAlmostEqual(float(row["angle"][0]), math.radians(30), places=5)
        self.assertTrue(math.isnan(row["angle"][1]))

    def test_a_hidden_thing_that_was_found_is_not_counted(self):
        rows = self.rows(thing("metal", [10, 10, 50, 50]), thing("plastic", [60, 10, 90, 50], visible_ratio=0.2))
        said = {"cls": np.array([1, 1]), "score": np.array([0.9, 0.8]), "box": np.array([[10, 10, 50, 50], [60, 10, 90, 50.0]]), "angle": np.zeros(2), "confidence": np.zeros(2)}
        score = BeltScore(rows, [said], [said], CLASSES)
        self.assertEqual(score.at(0.4).at_threshold(), {"precision": 0.0, "recall": 0.0, "false": 1})
        self.assertEqual(score.taken_for(0.4)["metal"], {"metal": 0, "plastic": 1, "other": 0, "missed": 0})

    def test_other_taken_for_metal_is_a_false_answer(self):
        rows = self.rows(thing("metal", [10, 10, 50, 50]), thing("other", [100, 10, 150, 60]))
        said = {"cls": np.array([0, 0]), "score": np.array([0.9, 0.5]), "box": rows[0]["box"], "angle": np.zeros(2), "confidence": np.zeros(2)}
        score = BeltScore(rows, [said], [said], CLASSES)
        self.assertEqual(score.at(0.4).at_threshold(), {"precision": 0.5, "recall": 1.0, "false": 1})
        self.assertEqual(score.at(0.6).at_threshold(), {"precision": 1.0, "recall": 1.0, "false": 0})
        self.assertEqual(score.ap()["picked"]["mAP50"], 1.0)

    def test_answers_for_lying_things_only(self):
        rows = self.rows(thing("metal", [10, 10, 50, 50]), thing("metal", [100, 10, 150, 60], lying=True))
        said = {"cls": np.array([0, 1]), "score": np.array([0.9, 0.9]), "box": rows[0]["box"], "angle": np.zeros(2), "confidence": np.zeros(2)}
        self.assertEqual(BeltScore(rows, [said], [said], CLASSES).taken_for(0.4, lambda row: row["lying"])["metal"], {"metal": 0, "plastic": 1, "other": 0, "missed": 0})


if __name__ == "__main__":
    unittest.main()
