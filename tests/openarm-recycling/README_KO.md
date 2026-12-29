# openarm-recycling

[English](README.md)

벨트를 사이에 두고 마주 선 OpenArm 두 대로 하는 분리수거. 로봇마다 한 팔은 캔 (노란 통), 다른 팔은 PET 병 (파란 통) 을 맡는다. 첫 로봇이 놓친 것은 둘째 로봇이 집고, 남은 것은 벨트 끝의 회색 통으로 떨어진다.

지금 있는 것: 로봇 두 대가 선 벨트의 시뮬레이터, 무작위로 나오는 물건, 어디서 끝났는지 세기, 그리고 집기의 첫 모습. 시뮬레이션만 한다.

| 폴더 | 무엇 |
|---|---|
| `simulator/` | 벨트 줄: 월드, 로봇 두 대, 물건, 세기, 그림. 제어기가 없는 부분 (`belt_world`) 은 `data-make` 도 쓴다 |
| `engine/planning/` | 월드에 선 팔 하나: IK, 벨트 · 통과의 충돌, 닿는 곳 |
| `configs/` | `line.yaml` (벨트 · 통 · 보는 자리 · 카메라), `items.yaml` (물건), `worlds/line.yaml` (벨트 · 받침대 · 통 · 로봇), `objects/` (위가 뚫린 통 · 물건) |
| `data-make/` | 벨트의 학습 그림 |
| `ml/` | 검출기 학습 |

물건은 4 m 벨트의 한쪽 끝에서 들어온다. 로봇 1 이 한쪽에, 로봇 2 는 1.9 m 뒤의 건너편에, 저마다 노란 통과 파란 통 사이에 선다. 위에서 보면 로봇 2 의 통은 뒤집혀 있다. 마주 서는 까닭: 손은 제 쪽 난간 바로 옆의 것을 못 잡는다. 로봇 1 이 거기서 못 잡는 것은 로봇 2 에게는 먼 쪽이다. `--layout one_side` 는 둘을 한쪽에 세운다.

`--pick` 이면 로봇이 일한다: 노란 통 쪽의 팔은 캔을, 다른 팔은 PET 를 집는다. 물건의 자리는 시뮬레이터가 알려 준다 (아직 카메라가 아니다). 팔은 물건과 만날 자리를 찾아, 벨트와 함께 따라가며 닫고, 들고, 제 통 위에서 놓는다. 모든 움직임은 tests/openarm 과 같은 제어기의 목표다. `--film VIEW` 는 도는 동안 한 자리에서 본 그림을 쓴다. 다가가는 손은 집을 물건과 옆의 물건을 건드리지 않고, 곧은 길이 닿으면 위로 넘어간다. 모터는 용수철처럼 팔을 받쳐서 무게에 손이 처진다: 모든 길은 그만큼 (관절에 걸리는 무게 ÷ 모터의 게인) 더 높이 시키고, 남는 것은 재어서 더한다. 가던 길이 끊기면 (E-STOP, 또는 팔이 스스로 섰을 때) 그 팔은 까닭을 말하고 일을 끝낸다. 이 부분은 아직 덜 됐다: 대부분의 물건이 그냥 지나간다.

로봇마다 App 이 따로이고, [tests/openarm](../openarm) 의 노드 (제어기 · 한계 · 충돌 검사 · E-STOP) 를 거기 소스 그대로 빌드해 돌린다.

## 빌드와 실행

팔 모델 v1.0 은 이 저장소에 없다. `make-config.sh` 가 가지고 있는 곳의 URDF 와 패키지를 받아 `artifacts/` (git 에 안 들어간다) 를 만든다: 패키지의 자리와 URDF 사본.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build -j
./make-config.sh --urdf arm.urdf --package openarm_description=DIR --package openarm_bimanual_moveit_config=DIR --package realsense2_description=DIR

# 실시간으로 Ctrl-C 까지. 로봇의 문은 9000 · 9001
./build/simulator --config artifacts/app.yaml --world configs/worlds/line.yaml

# 300 초를 되는 대로 빠르게, 끝에 센 것과 그림: `line.yaml` 의 자리들과 로봇마다 카메라 셋. 화면이 없어도 된다
./build/simulator --config artifacts/app.yaml --world configs/worlds/line.yaml --seed 1 --seconds 300 --pictures out

# 손이 벨트의 어디에 닿나: 숫자와 벨트 위의 색. --layout one_side: 로봇 두 대가 한쪽에
./build/reach --config artifacts/app.yaml --world configs/worlds/line.yaml --pictures out

ctest --test-dir build -R item_counter
```

로봇마다 가슴에 하나, 손목에 하나씩 카메라가 있다 (`configs/line.yaml` 의 `cameras`: 링크 · 렌즈 · 숙임). 가슴 카메라는 URDF 보다 21° 덜 숙인다: 그래야 벨트의 폭이 양쪽 난간까지 다 보인다.

물건은 검출기가 배우는 것과 같다 (`configs/items.yaml`). `ItemShop` 이 종류와 만드는 이를 고른다: `FileItems` (물건 파일을 늘이고 다시 칠한다) 또는 `simulator/items/shapes` 의 숫자로 지어낸 모양 (캔 · 병 · 종이팩 · 컵). `Crusher` 가 밟고 쥐고 꺾고, `PrintMaker` 가 물건마다 겉그림을 새로 그린다. 씨가 같으면 나오는 물건도 같다. 끝난 물건은 계속 세지만 월드에는 새것 8 개만 남긴다 (`feed.keep`): 통에 쌓이면 하나마다 물리가 느려진다.
