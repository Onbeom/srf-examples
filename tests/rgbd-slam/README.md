# rgbd-slam

손에 든 RealSense (+ 라즈베리파이 하나) 로 큰 사무실을 걸으며 SLAM 하는 시험 ws. 바퀴 · IMU · 라이다가 없다 — 움직임을 아는 것은 카메라 (depth + 색) 뿐이다.
points-map-surface 와 같은 짜임 (engine · simulator · viz/web · 스크립트) 이되 로봇이 "손에 든 카메라" 하나다.

```
./run-simulator.sh               # 사람이 office (30 x 18 m) 를 계속 걷는다 (창). --walk once | off, --no-visual, --speed-walk 0.6, --speed 2
./run-simulator-vizweb.sh        # + 웹 Viz → http://localhost:8080/
./sim.sh                         # 창 없이 돌리고 walk_check 가 SLAM 위치 오차를 1 초마다 잰다 (SECONDS_TO_WALK=290 이 한 바퀴)
```

## 구성
- engine/: RealSenseNode · 재구성 · cartographer (points 만, `odom_static`, delta cost weight 0, 넓은 검색 창, `visual_topic`) · 지도 노드. odom → base_footprint 는 고정 TF (움직임을 모른다).
- simulator/: office 월드 (srf-simulator 의 worlds::OfficeWorld) · 렌더 · 진실 화면 · 시뮬 RealSense (realsense-srf/sim) 도 라이브러리 것 · handheld 로봇 (몸은 srf_simulator::Drone, 그 odom 은 안 쓴다) · walker.hpp (웨이포인트를 따라 걷고 손 흔들림).
- walk_check.cpp: 진실 (sim/truth) 과 map → base_footprint 를 비교한다. rgbd_slam.cpp: 걷는 사람의 ctest.
- 튜닝: `RGBD_SLAM_PARAMS="num_matching_points=300,min_score=0.5"` 로 cartographer 값을 덮는다 (정해지면 기본값으로 옮기고 지울 것). 매칭 점수 로그: `SRF_CARTOGRAPHER_MATCH_DEBUG=1`.

## 지금까지의 결과 (시뮬레이터, headless, 1 배속, 한 번씩)
- 70 초 걷기: 위치 오차 평균 0.53 m · 최대 1.4 m.
- 한 바퀴 290 초: 약 190 초까지 1 ~ 1.5 m 안, 220 ~ 250 초 (북쪽 방 구간) 에서 2 → 9 m 로 틀어지고 루프를 닫은 뒤에도 못 돌아온다 (평균 2.14 m · 최대 9.57 m).
- 시작이 중요하다: 매칭이 시작되기 전에 걷기 시작하면 yaw 가 처음부터 ~30° 틀어진다 → 걷기는 5 초 서 있다 출발 (`--walk-delay`).

## 이어서 할 일 (월요일)
1. 시각 오도메트리가 사실상 안 먹는다 (시뮬 영상에서 특징점 7 ~ 26 개 · 맞는 짝 0). 시뮬 텍스처 · 특징점 검출을 손봐서 `--no-visual` 과 비교한다.
2. 좁은 방 · 문을 여러 번 지나는 구간에서 depth 만으로 위치가 무너진다: 매칭 점 수 · 창 · min_score · 루프 클로저 튜닝.
3. 맵 저장 → localization 모드, Qt/web Viz 화면 확인, 실제 RealSense + Pi (실기 설정) 는 아직 안 했다.
