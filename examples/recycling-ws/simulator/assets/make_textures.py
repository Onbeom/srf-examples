#!/usr/bin/env python3
"""직접 찍은 사진(photos/<폴더>/orig*.jpg) → 시뮬레이터 텍스처.
  공용 물건 (srf-simulator 기본 물건: 코카-콜라 캔 · 포켓몬 소다 PET · 에몽 우유팩 · 아크릴 벽 · 카펫 바닥) 의 그림은
  srf-simulator data/textures/<이름>.jpg (투명이 있는 PET 둘레는 .png) 로 줄여서 낸다 (골판지 상자 포함 — 모두 공용).

  tools/.venv/bin/python simulator/assets/make_textures.py

자르는 영역은 사진 크기에 대한 비율 (x0, y0, x1, y1). 사진을 새로 찍으면 비율만 고치면 된다.
원통(캔)·5각 기둥(페트)은 정면 사진의 가로를 각도로 펴서(asin) 앞·뒤 두 장을 이어 한 바퀴로 만든다.
"""
import math
from pathlib import Path

import numpy as np
from PIL import Image, ImageOps

ROOT = Path(__file__).resolve().parent / "photos"
LIB = Path(__file__).resolve().parents[4] / "libs" / "srf-simulator" / "data" / "textures"


def load(path):
    return ImageOps.exif_transpose(Image.open(ROOT / path)).convert("RGB")


def crop(path, box):
    im = load(path)
    w, h = im.size
    return im.crop((int(box[0] * w), int(box[1] * h), int(box[2] * w), int(box[3] * h)))


def unwrap(im, width, height, spread=0.85):
    """원통 정면 사진 → 반 바퀴 펼친 그림. spread: 양쪽 가장자리(번쩍임·찌그러짐)를 뺀 각도 비율"""
    a = np.asarray(im.resize((im.width, height), Image.BICUBIC))
    out = np.zeros((height, width, 3), dtype=np.uint8)
    for u in range(width):
        theta = (u / (width - 1) - 0.5) * math.pi * spread
        x = (math.sin(theta) / 2 + 0.5) * (im.width - 1)
        out[:, u] = a[:, int(round(x))]
    return Image.fromarray(out)


def wrap(front, back, size=(1024, 512)):
    half = size[0] // 2
    out = Image.new("RGB", size)
    out.paste(unwrap(front, half, size[1]), (0, 0))
    out.paste(unwrap(back, half, size[1]), (half, 0))
    return out


def clear_alpha(im, floor=70):
    """투명 페트: 뒤 흰 종이가 비친 밝고 무채색인 곳은 반투명, 라벨(색·글씨)은 불투명"""
    a = np.asarray(im).astype(np.float32) / 255.0
    sat = a.max(axis=2) - a.min(axis=2)
    bright = a.mean(axis=2)
    opaque = np.clip((sat - 0.08) / 0.15, 0, 1)
    opaque = np.maximum(opaque, np.clip((0.55 - bright) / 0.25, 0, 1))  # 진한 글씨
    alpha = (floor + (255 - floor) * opaque).astype(np.uint8)
    return Image.fromarray(np.dstack([np.asarray(im), alpha]), "RGBA")


def ellipse(path, cx, cy, rx, ry):
    """비스듬히 찍은 원 (타원 가운데 · 반지름) → 정사각 그림 (원이 그림에 꽉 차게)"""
    return load(path).crop((cx - rx, cy - ry, cx + rx, cy + ry))


def quad(path, corners, size):
    """사진 속 사각형 (왼쪽 위 · 왼쪽 아래 · 오른쪽 아래 · 오른쪽 위) → 반듯한 그림"""
    return load(path).transform(size, Image.QUAD, corners, Image.BICUBIC)


def hue_to(im, hue):
    """색조만 바꾼다 (0 ~ 1, 0.25 ≈ 녹색) — 밝기 · 무늬는 그대로"""
    h, sat, v = im.convert("HSV").split()
    return Image.merge("HSV", (h.point(lambda _: int(hue * 255)), sat, v)).convert("RGB")


def save(im, path, size=None):
    if size:
        im = im.resize(size, Image.BICUBIC)
    im.save(ROOT / path)
    print("→", path, im.size)


def save_lib(im, name, size):
    """srf-simulator 기본 물건의 그림: 줄여서 (불투명은 JPEG, 투명이 있으면 PNG)"""
    im = im.resize(size, Image.LANCZOS)
    path = LIB / (name + (".png" if im.mode == "RGBA" else ".jpg"))
    if im.mode == "RGBA":
        im.save(path, optimize=True)
    else:
        im.convert("RGB").save(path, quality=85, optimize=True)
    print("→", path.relative_to(LIB.parents[2]), im.size, f"{path.stat().st_size // 1024} KB")


def main():
    # 코카-콜라 250ml 캔: 위·아래 알루미늄 테를 뺀 몸통 (한 바퀴)
    save_lib(wrap(crop("coca-cola-250ml/orig_front.jpg", (0.375, 0.20, 0.645, 0.715)),
                  crop("coca-cola-250ml/orig_back.jpg", (0.335, 0.20, 0.600, 0.745))), "coca_cola_250ml_wrap", (512, 256))
    # 포켓몬 몬스터볼 소다 220ml: 어깨 아래 몸통 (장난감 마개는 시뮬레이터에 없다)
    pet = wrap(crop("pokemon-monsterball-soda-220ml/orig_front.jpg", (0.365, 0.30, 0.600, 0.700)),
               crop("pokemon-monsterball-soda-220ml/orig_back.jpg", (0.355, 0.30, 0.590, 0.690)))
    save_lib(clear_alpha(pet), "pokemon_soda_220ml_wrap", (512, 256))
    bare = crop("pokemon-monsterball-soda-220ml/orig_bare.jpg", (0.345, 0.36, 0.615, 0.820))
    save_lib(clear_alpha(wrap(bare, bare), floor=45), "pokemon_soda_220ml_bare_wrap", (512, 256))
    # 남양 에몽 190ml: 앞면 · 옆면 (뒷면 사진은 없어 물건이 앞면을, 왼쪽은 오른쪽 옆면을 쓴다)
    for name, folder, front, side in (
        ("choco_emong_190ml", "namyang-chocoemong-190ml", (0.355, 0.185, 0.615, 0.640), (0.325, 0.245, 0.550, 0.705)),
        ("matcha_emong_190ml", "namyang-malchaemong-190ml", (0.355, 0.200, 0.625, 0.760), (0.345, 0.235, 0.570, 0.765)),
    ):
        save_lib(crop(f"{folder}/orig_front.jpg", front), f"{name}_front", (250, 550))
        save_lib(crop(f"{folder}/orig_side.jpg", side), f"{name}_side", (185, 550))
    # 코카-콜라 캔 뚜껑 판 · 바닥 (사용자가 준 사진 — 비스듬히 찍어 타원인 것을 원으로 편다: 가운데 · 가로 · 세로 반지름 (화소))
    save_lib(ellipse("coca-cola-250ml/orig_top.jpg", 434, 297, 238, 202), "coca_cola_250ml_lid", (512, 512))
    save_lib(ellipse("coca-cola-250ml/orig_bottom.jpg", 545, 342, 200, 232), "coca_cola_250ml_bottom", (512, 512))
    # 초코에몽 윗면 (사용자가 준 사진의 뒤쪽 왼쪽 팩 윗면, 원근을 펴서) · 말차에몽은 같은 윗면을 녹색으로 (윗면 사진이 없다)
    top = quad("namyang-chocoemong-190ml/orig_top.jpg", (201, 151, 180, 175, 290, 181, 295, 164), (250, 185))
    save_lib(top, "choco_emong_190ml_top", (250, 185))
    save_lib(hue_to(top, 0.25), "matcha_emong_190ml_top", (250, 185))
    # 우유팩 밑면 (사용자가 준 흰 팩 사진): 밝기만 남긴다 — 물건이 자기 색을 곱한다 (팩마다 바닥 색이 다르다)
    save_lib(ImageOps.autocontrast(ImageOps.grayscale(quad("milk-carton-bottom/orig.jpg", (115, 15, 8, 150, 215, 300, 296, 172), (270, 200))), cutoff=1).convert("RGB"),
             "emong_190ml_bottom", (270, 200))
    # 바닥 카펫 (반복 무늬): 가운데 정사각
    save_lib(crop("carpet-floor/orig.jpg", (0.10, 0.25, 0.90, 0.85)), "carpet_floor", (512, 512))
    # 아크릴 벽 패널
    save_lib(crop("acrylic-wall/orig.jpg", (0.02, 0.33, 0.91, 0.78)), "acrylic_wall", (512, 256))
    # 골판지 상자 (CardboardBox): 큰 면 · 옆면 · 무늬 없는 면 (위아래)
    save_lib(crop("cardboard-obstacle/orig_big.jpg", (0.01, 0.33, 0.95, 0.94)), "cardboard_big", (512, 330))
    save_lib(crop("cardboard-obstacle/orig_side.jpg", (0.22, 0.04, 0.65, 0.95)), "cardboard_side", (150, 320))
    save_lib(crop("cardboard-obstacle/orig_big.jpg", (0.10, 0.40, 0.60, 0.80)), "cardboard_plain", (256, 256))


if __name__ == "__main__":
    main()
