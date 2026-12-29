import cv2
import numpy as np


class Misses:
    """놓친 것과 헛것. 장면마다 하나씩, 가장 나쁜 것부터 그림 한 장으로: 놓친 것은 잘 보일수록, 헛것은 점수가 높을수록 나쁘다"""

    def __init__(self, answers, classes):
        self.classes, found = classes, []
        for row, f, got in zip(answers.rows, answers.served, answers.pairs):
            hit = np.isin(np.arange(len(row["cls"])), got)
            found += [(float(row["visible"][j]), f"missed {classes[row['cls'][j]]}", row, row["box"][j], (0, 0, 255)) for j in np.flatnonzero(~hit)]
            found += [(float(f["score"][i]), f"false {classes[f['cls'][i]]} {f['score'][i]:.2f}", row, f["box"][i], (255, 0, 255)) for i in np.flatnonzero(got < 0)]
        first = {}
        for one in sorted(found, key=lambda x: -x[0]):
            first.setdefault((one[2]["scene"], one[1].split()[0]), one)  # 같은 장면의 여러 장이 시트를 채우지 않게
        self.found = list(first.values())

    def draw(self, path, columns=4, rows=6):
        out = np.zeros((rows * 360, columns * 640, 3), np.uint8)
        for k, (_, words, row, box, color) in enumerate(self.found[:columns * rows]):
            image = cv2.imread(row["image"])
            for c, b in zip(row["cls"], row["box"]):
                cv2.rectangle(image, tuple(b[:2].astype(int).tolist()), tuple(b[2:].astype(int).tolist()), (0, 180, 0), 1)
                cv2.putText(image, self.classes[c], (int(b[0]) + 2, int(b[3]) - 4), cv2.FONT_HERSHEY_SIMPLEX, 0.4, (0, 180, 0), 1, cv2.LINE_AA)
            cv2.rectangle(image, tuple(box[:2].astype(int).tolist()), tuple(box[2:].astype(int).tolist()), color, 3)
            cv2.putText(image, f"{row['camera']}: {words}", (6, 350), cv2.FONT_HERSHEY_SIMPLEX, 0.7, color, 2, cv2.LINE_AA)
            y, x = k // columns * 360, k % columns * 640
            out[y:y + 360, x:x + 640] = image
        cv2.imwrite(str(path), out, [cv2.IMWRITE_JPEG_QUALITY, 88])
