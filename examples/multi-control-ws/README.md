# multi-control-ws

로봇 여러 대 (지금은 2대) 를 노트북의 viz-web (서버) 하나로 조종하는 ws. 짜임은 recycling-ws · points-map-surface 와 같다 (`engine/` · `simulator/` · `viz/web` · 실행 스크립트).

- **로봇 이름 = 앱 이름 = 호스트명** (`$HOSTNAME`, 겹치면 `SRF_ROBOT_NAME` / `--name`). 토픽 이름은 그대로고, viz 가 앱 이름으로 구독 · 명령을 가린다 (`net::app_named`).
- 로봇이 viz 서버로 붙어 간다 (`SRF_VIZ_SERVER=<PC>:9100`, 로봇의 `run.sh`). 로봇 쪽은 9000 으로도 기다린다.

```
./run-simulators.sh        # robot1 :9000 · robot2 :9001, 창 없이 (NAMES="a b" PORT0=9200 로 바꾼다)
./run-viz-web.sh           # http://localhost:8080/  (로봇 접속 :9100)
./stop-simulator.sh
```

시뮬레이터 하나씩 직접 띄울 때 (포트 · 지도 폴더만 다르게 주면 한 PC 에서 여러 대):

```
SRF_VIZ_SERVER=127.0.0.1:9100 ./build/multi_control_simulator --headless --world room --name robot1 --port 9000 --maps /tmp/maps1
SRF_VIZ_SERVER=127.0.0.1:9100 ./build/multi_control_simulator --headless --world room --name robot2 --port 9001 --maps /tmp/maps2
```

`--world room|town` (드론은 town) · `--name` · `--port` · `--maps` (지도 폴더). 같은 월드에서 여러 대를 보려면 `--world` 를 같게 준다.

## viz 에서 보이는 것

![2D 맵: 두 로봇이 한 지도 위에 — 로봇 표 · 바닥 지도 · 마커](docs/images/multi-2d.png)

| 어디 | 무엇 |
|---|---|
| **Robots** 탭 | 붙은 로봇 · 표시 이름 · 연결 상태. `2D 맵 열기` / `3D 맵 열기 (여러 로봇)` 버튼 |
| **2D 맵** · **3D 맵** 탭 (왼쪽 아래) | **로봇 표**: 행 = 로봇, 맨 앞 "전체" = 그 로봇 전체 켜기 · 끄기, 열 = TF · Scan · Points · 모델 · Plan · Local · Trail · 마커 (로봇마다 따로). 이름 = 명령 대상, 이름 밑 = 그 로봇이 지금 보는 지도, `기준` = 그 지도를 바닥 지도로 |
| 2D 맵 · 3D 맵 (오른쪽 아래) | **바닥 지도**: 지도 하나만 골라 그 위에 체크한 로봇들을 겹쳐 본다. 맨 위 "공통" = 같은 지도 (origin · id 같음) 를 가진 로봇들을 한 줄로 묶음 |
| **SLAM / Map** 패널 | 고른 로봇의 지도 목록만 (`이름 · origin/id`). `다른 로봇에서 지도 복사해 오기` → 팝업 |
| **지도 마커 · 구역** 패널 | 고른 로봇의 마커 · 구역 (찍기 · 편집 · 저장). 2D · 3D 에는 로봇마다 자기 것이 그려진다 |
| **Teleop** 패널 | 로봇 체크박스로 여러 대에 동시에 명령 |

![3D 맵: 같은 바닥 지도 위에 로봇과 점](docs/images/multi-3d.png)

- **바닥 지도 고르기**: 그 지도를 불러와 쓰는 로봇이 있으면 그 로봇의 지도 (live) 를, 아무도 안 쓰면 저장된 지도 (`map.pgm`) 를 받아 와 그린다 (2D 칸만). 고른 것은 브라우저 localStorage 에 저장돼 새로고침해도 유지된다.
- **표의 체크** (로봇별 켜기 · 끄기) 도 새로고침 뒤 유지된다. 새로 붙은 로봇은 켜진 채 나온다.

### 지도 복사와 지도 id

![다른 로봇의 지도를 복사해 오기](docs/images/map-copy.png)

- 지도마다 **origin** 과 **id** 가 있다 (`map.id`). 처음 만들 때 `origin = id`; 복사본은 origin 을 이어 받고, 지도를 고치거나 다시 저장하면 id 만 새로 바뀐다. origin · id 가 모두 같은 지도는 "같은 지도"로 묶인다.
- 로봇끼리는 서로 연결되지 않는다. PC 의 viz 가 한 로봇에서 파일을 읽어 (`get_map_file`) 다른 로봇에 쓴다 (`put_map_file`, 256 KiB 조각).
- 복사본을 쓰려면 `복사하고 사용` (복사 후 load → localization) 또는 `복사만` 후 목록에서 load.

## 알려진 한계

- 각 로봇의 SLAM `map` 원점은 시작 자리라, **SLAM 중인 로봇끼리**는 지도가 달라 겹쳐 보면 어긋난다. 같은 지도를 불러와 localization 한 로봇끼리만 위치가 맞는다 (마커도 같다).
- 받아 온 저장 지도는 2D 만 그린다 (3D 표면 없음). 복사 뒤 `slam_state.bin` 으로 localization 이 이어지는지는 시뮬레이터에서만 보았다.
- Qt viz 에는 아직 없다 (웹만).

## 진행
- [x] ws 골격: 빌드 · 시뮬레이터 2대 · 앱 이름
- [x] `publish(to)` (srf-engine): 특정 앱에게만 명령
- [x] viz-web: 로봇 찾기 · 실행 중 연결 · 로봇별 상태 · 로봇 선택 · 표시 이름 · initialpose
- [x] 2D 맵 · 3D 맵: 로봇 표 (로봇별 오버레이) · 바닥 지도 · 공통 지도
- [x] 지도 복사 · 지도 origin / id · 로봇별 마커
- [ ] Qt viz
- [ ] 실기 (pak · pa23) 에서 새 엔진 (마커 노드) 확인
