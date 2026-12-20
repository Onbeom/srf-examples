"""slam_trial 이 적은 지도 (map.txt) 를 기준 지도 (시뮬레이터 방) 에 겹쳐 센다: slam_trial_report.py DIR [기준 map.pgm]
  가짜 벽: SLAM 은 벽이라는데 기준 지도의 벽에서 0.15 m 넘게 떨어진 칸 (물건 없이 --items 0 으로 띄운다)
  구멍: 빈 칸 6 개 넘게 둘러싸인 모름 칸 · 덮음: 기준의 빈 칸 중 SLAM 도 빈 칸이라 한 비율 · 벽 찾음: 기준의 벽 중 0.1 m 안에 SLAM 벽이 있는 비율"""
import sys
from pathlib import Path
import numpy as np

out = Path(sys.argv[1])
ref_path = Path(sys.argv[2]) if len(sys.argv) > 2 else Path(__file__).resolve().parents[2] / "artifacts/srf_recycling_ws/maps/recycling_facility/map.pgm"
RES, OX, OY = 0.05, -0.5, -0.5  # recycling_facility/map.yaml

f = open(ref_path, "rb"); f.readline(); line = f.readline()
while line.startswith(b"#"): line = f.readline()
rw, rh = map(int, line.split()); f.readline()
ref = np.frombuffer(f.read(), np.uint8).reshape(rh, rw)[::-1]  # 행 0 = y 가장 작은 줄
ref_wall, ref_free = ref < 50, ref > 250

head, data = (out / "map.txt").read_text().split("\n", 1)
w, h, res, ox, oy, mx, my, myaw, tx, ty, tyaw = [float(v) for v in head.split()]
w, h = int(w), int(h)
grid = np.array(data.split(), dtype=int).reshape(h, w)
occ, free, unknown = grid >= 65, (grid >= 0) & (grid < 35), grid < 0

def to_world(x, y):  # map 좌표 → 진실 좌표 (출발 자리를 맞댄다)
    dx, dy = x - mx, y - my
    lx, ly = np.cos(myaw) * dx + np.sin(myaw) * dy, -np.sin(myaw) * dx + np.cos(myaw) * dy
    return tx + np.cos(tyaw) * lx - np.sin(tyaw) * ly, ty + np.sin(tyaw) * lx + np.cos(tyaw) * ly

def to_map(x, y):
    dx, dy = x - tx, y - ty
    lx, ly = np.cos(tyaw) * dx + np.sin(tyaw) * dy, -np.sin(tyaw) * dx + np.cos(tyaw) * dy
    return mx + np.cos(myaw) * lx - np.sin(myaw) * ly, my + np.sin(myaw) * lx + np.cos(myaw) * ly

def centers(mask, res, ox, oy):
    iy, ix = np.nonzero(mask)
    return ox + (ix + 0.5) * res, oy + (iy + 0.5) * res

def nearest(ax, ay, bx, by):  # a 의 점마다 b 까지 가장 가까운 거리
    if len(bx) == 0: return np.full(len(ax), np.inf)
    return np.sqrt(((ax[:, None] - bx[None]) ** 2 + (ay[:, None] - by[None]) ** 2).min(1))

wx, wy = to_world(*centers(occ, res, ox, oy))
rx, ry = centers(ref_wall, RES, OX, OY)
inside = (wx > 0.1) & (wx < 2.2) & (wy > 0.1) & (wy < 1.9)  # 방 안쪽만 (바깥 벽 너머로 샌 것은 뺀다)
false_wall = int(((nearest(wx, wy, rx, ry) > 0.15) & inside).sum())
p = np.pad(free, 1)
around = sum(p[1 + dy:h + 1 + dy, 1 + dx:w + 1 + dx] for dy in (-1, 0, 1) for dx in (-1, 0, 1) if dy or dx)
holes = int((unknown & (around >= 6)).sum())
fx, fy = to_map(*centers(ref_free, RES, OX, OY))
ix, iy = np.floor((fx - ox) / res).astype(int), np.floor((fy - oy) / res).astype(int)
ok = (ix >= 0) & (ix < w) & (iy >= 0) & (iy < h)
covered = free[iy[ok], ix[ok]].sum() / max(1, len(fx))
found = (nearest(rx, ry, wx, wy) <= 0.1).mean()

pose = np.loadtxt(out / "pose.csv", delimiter=",", skiprows=1)
error = np.hypot(pose[:, 1] - pose[:, 4], pose[:, 2] - pose[:, 5])
yaw = np.abs(np.arctan2(np.sin(pose[:, 3] - pose[:, 6]), np.cos(pose[:, 3] - pose[:, 6]))) * 180 / np.pi
print(f"자세 오차 평균 {error.mean():.3f} · 가장 큰 {error.max():.3f} · 끝 {error[-1]:.3f} m | 방향 평균 {yaw.mean():.1f} · 가장 큰 {yaw.max():.1f} · 끝 {yaw[-1]:.1f}° | "
      f"가짜 벽 {false_wall} 칸 · 구멍 {holes} 칸 · 덮음 {covered * 100:.0f} % · 벽 찾음 {found * 100:.0f} %")
try:  # 눈으로 볼 그림: SLAM 지도 (벽 검정 · 빈 곳 흰색 · 모름 회색) 위에 기준 벽 (빨강) 과 가짜 벽 (파랑)
    from PIL import Image
    S = 6
    img = np.full((h, w, 3), 128, np.uint8); img[free] = 255; img[occ] = 0
    fw = np.zeros(len(wx), bool); fw[:] = (nearest(wx, wy, rx, ry) > 0.15) & inside
    oy_i, ox_i = np.nonzero(occ); img[oy_i[fw], ox_i[fw]] = (40, 80, 255)
    big = np.kron(img, np.ones((S, S, 1), np.uint8))
    bx, by = to_map(rx, ry)
    px, py = ((bx - ox) / res * S).astype(int), ((by - oy) / res * S).astype(int)
    keep = (px >= 0) & (px < w * S) & (py >= 0) & (py < h * S)
    big[py[keep], px[keep]] = (255, 0, 0)
    Image.fromarray(big[::-1]).save(out / "map.png")
except ImportError:
    pass
