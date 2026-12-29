[English](README.md) · 한국어

# data-make — 벨트 검출기의 학습 그림

재활용 공장의 벨트를 OpenArm 로봇의 카메라가 본 그대로 그리고 정답을 같이 낸다: 어느 것이 캔 · 페트병 · 그 밖의 것인지, 어디 있는지, 어느 쪽으로 누웠는지. 학습은 [../ml/object-detect](../ml/object-detect).

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build -j
python make.py config/data.yaml --urdf arm.urdf --package openarm_description=DIR                      # 끝까지. 멈췄다 다시 불러도 이어 만든다
python make.py config/data.yaml --urdf arm.urdf --package openarm_description=DIR --out /tmp/d --count 24   # 묶음마다 24 장만 (견본 보기)
ctest --test-dir build && python -m unittest discover -s tests
```

팔의 URDF 와 메시는 이 저장소에 없다: ROS 2 패키지 `openarm_description` 의 것을 쓴다. URDF 는 두 손과 카메라가 달린 로봇 하나다. 파이썬에는 numpy · opencv · pillow · PyYAML 이 있어야 한다.

나오는 것: `out/v3/<묶음>/{images/*.jpg, masks/*.png, labels.jsonl}` 와 정답을 그려 넣은 `sample_<묶음>.jpg`. git 에는 넣지 않는다. 마스크는 제 그림과 같은 크기다: 값 n 은 `objects` 의 n 번째 (1 부터) 물건, 0 은 나머지.

| 묶음 | 장수 | 무엇을 묻나 |
|---|---|---|
| `train` | 40 000 | 배우기 |
| `val` | 1 000 | 가장 좋은 에폭 고르기: 다른 묶음에 없는 물건 |
| `test` | 2 000 | 새 장면, 물건은 같은 규칙으로 |
| `test_new` | 1 000 | 본 적 없는 물건, 다만 본 적 있는 종류의 모양 ([../configs/objects/new](../configs/objects/new)) |

묶음마다 씨가 다르다. 씨가 겹치거나 `val` · `test_new` 의 물건 파일이 `train` 에도 있으면 `make.py` 가 멈춘다. `train` 은 캔 · 병 · 종이팩의 크기를 범위 안에서 아무렇게나 고르므로, `test_new` 는 모르는 종류의 모양을 묻는 것이 아니다: 그 캔은 크기 · 그림 · 뚜껑 · 찌그러짐이 다른 캔이다. `val` · `test_new` 의 물건과 3 mm 안으로 같은 크기는 다시 뽑는다 (items.yaml 의 `avoid`, 빠진 것이 있으면 `make.py` 가 멈춘다). 이 생성기와 아무 상관 없는 시험은 진짜 사진뿐이다.

`val` 이 제 물건을 가진 까닭: `train` 처럼 만든 `val` 은 망이 `train` 을 외우기만 할 때 알아채지 못한다. 첫 학습에서 진짜 사진의 점수가 떨어지는 동안에도 그것은 올랐다. v2 의 그림은 이 `val` 보다 먼저 만들어서, 그 `train` 에는 `val` 의 크기와 3 mm 안인 캔 · 병이 조금 있을 수 있다.

| 파일 | 하는 일 |
|---|---|
| `config/data.yaml` | 이 폴더의 숫자: 장수 · 떨어뜨리기 · 재질 · 빛 · 로봇의 자세 · 카메라를 흔드는 폭 · 센서 · JPEG |
| [`../configs`](../configs) `items.yaml` · `line.yaml` | 물건 · 벨트의 높이 · 카메라의 렌즈와 링크: 시뮬레이터와 같은 파일 |
| [`../simulator`](../simulator) | 물건 · 겉그림 · 월드를 읽기 · 물건을 놓는 자세 · 로봇의 그림 · 링크에 단 카메라. 벨트 줄 시뮬레이터가 쓰는 바로 그 클래스 (`belt_world`) 를 링크한다 |
| `src/scene` | 물리로 벨트에 떨어뜨린다 |
| `src/robot` · `src/camera` | 두 팔의 자세를 고른다 · 카메라 셋 가운데 하나를 겨눠 그린다 |
| `src/output` | 그림과 `labels.jsonl` 의 한 줄을 쓴다 |
| `belt_pictures.py` · `label_check.py` · `sheet.py` | 조각마다 생성기를 부른다 · 정답을 모두 검사한다 · 견본을 그린다. 나눠 돌리기와 카메라 느낌은 `srf_gym.synthetic` 에 |

- **카메라**: 가슴 (D455) 60 %, 손목 (D405) 둘이 20 % 씩. 받침 높이는 장면마다 0.42 – 0.62 m 에서 고르고 가슴 카메라의 기울기가 따라간다. 높이는 정답에 있다 (`scene.raised`, 0.42 에서 위로 m).
- **모양과 겉그림을 지어낸다**: 캔 · 병의 70 %, 그 밖의 것의 절반. 첫 망은 캔 · 병 파일 9 개와 그림 13 장으로 배워서, 다 보이는 캔 가운데 아는 것은 99 % 를 찾았지만 새것은 64 % 만 찾았고 나머지는 거의 페트라 했다. 새 그림보다 새 모양이 더 어려웠다.
- **모든 종류가 같은 데서 겉그림을 받는다**: 그림으로는 종류를 알 수 없다. 상표는 없다.
- **캔 · 병의 42 % 는 찌그러졌고 거의 다 누워 있다.** 찌그러짐은 종류가 아니라 정답의 칸이다.
- **나머지의 종류 (`other`)**: 우유팩 · 상자 · 종이 · 컵. 이것이 없으면 망은 그것들을 캔이나 페트라 하거나, 봤다고 벌을 받는다.
- **`visible_ratio` 는 물건 전체에서 보이는 몫이다**: 다른 것이 가린 것도, 화면 끝이 자른 것도 친다. 묶음 v1 · v2 에서는 화면 끝을 치지 않아, 끝에 걸린 조각이 온전한 물건이었다. 0.3 밑이면 가르치지 않고, 배경이라고도 하지 않는다.
- **벨트의 틀 · 벽 · 바닥의 색이** 장면마다 바뀐다. v1 · v2 에서는 틀이 늘 같은 파랑이었다.
- **씨가 같아도 똑같은 파일이 다시 나오지 않는다.** 고른 값은 같지만 구르는 물건이 다른 데서 멈출 수 있다: 거의 다 그대로였고 가장 큰 차이는 33 mm 였다. 까닭은 모른다. 정답과 그림은 같은 순간에서 나오므로 서로 맞는다. 망 둘을 견주려면 test 를 다시 만들지 말고 그대로 둔다.

노트북 (RTX 5060 Laptop, 24 스레드) 에서 같은 GPU 로 학습하는 옆에서 생성기 8 개로 1 초에 25 장.

없는 것: 사람 손 · 병 속의 물 · 젖거나 더러운 벨트 · 유리 · 25 cm 쯤보다 큰 것.
