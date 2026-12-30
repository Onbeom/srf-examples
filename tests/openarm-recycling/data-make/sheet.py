import math

import cv2
import numpy as np

COLORS = {"metal": (0, 200, 255), "paper": (90, 140, 190), "carton": (60, 100, 255), "plastic": (255, 160, 0), "film": (255, 80, 220), "glass": (80, 220, 60), "styrofoam": (255, 255, 160), "other": (170, 170, 170)}  # BGR


def draw_sheet(folder, labels, path, columns=4):
    """앞의 그림들에 정답을 그린 격자: 색 = 종류 (이름도 적는다), 선 = 긴 축, 가는 상자 = 30 % 도 안 보여 가르치지 않는 것"""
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
