"""정답의 검사와 셈."""
import numpy as np
from PIL import Image

CLASSES = ("metal", "paper", "carton", "plastic", "film", "glass", "styrofoam", "other")


def faults(label, folder):
    """정답 한 줄에서 틀린 것들의 까닭"""
    out, (w, h) = [], (label["width"], label["height"])
    try:
        with Image.open(folder / label["image"]) as image:
            if image.size != (w, h):
                out.append(f"the picture is {image.size}")
    except OSError as error:
        out.append(str(error))
    if "mask" in label:
        try:
            with Image.open(folder / label["mask"]) as mask:
                count = np.bincount(np.asarray(mask).ravel(), minlength=len(label["objects"]) + 1)[1:]
            if count.tolist() != [o["pixels"] for o in label["objects"]]:
                out.append("the mask does not fit the objects")
        except OSError as error:
            out.append(str(error))
    for o in label["objects"]:
        x0, y0, x1, y1 = o["bbox"]
        if o["variant"] not in CLASSES:
            out.append(f"class {o['variant']}")
        if not (0 <= x0 < x1 <= w and 0 <= y0 < y1 <= h):
            out.append(f"box {o['bbox']}")
        if not 0 <= o["visible_ratio"] <= 1:  # 한두 화소만 보이면 0 으로 줄어든다
            out.append(f"visible_ratio {o['visible_ratio']}")
        if o["axis_deg"] is not None and (not o["lying"] or not -90 <= o["axis_deg"] <= 90):
            out.append(f"axis_deg {o['axis_deg']} of {o['variant']}")
    return out


def summary(labels):
    things = [o for x in labels for o in x["objects"] if o["visible"] and o["visible_ratio"] >= 0.3]
    cameras = {name: sum(x["camera"]["name"] == name for x in labels) for name in sorted({x["camera"]["name"] for x in labels})}
    kinds = {kind: sum(o["variant"] == kind for o in things) for kind in CLASSES}
    return f"{len(labels)} pictures {cameras}, objects {kinds}, crushed {sum(o['crushed'] for o in things)}, empty {sum(not x['objects'] for x in labels)}"
