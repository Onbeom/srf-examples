# multi-control-ws

로봇 2대를 노트북의 viz-web (서버) 하나로 조종하는 ws. 짜임은 recycling-ws · points-map-surface 와 같다 (`engine/` · `simulator/` · `viz/web` · 실행 스크립트).

- **로봇 이름 = 앱 이름 = 호스트명** (`$HOSTNAME`, 겹치면 `SRF_ROBOT_NAME` / `--name`). 토픽 이름은 그대로고, viz 가 앱 이름으로 구독 · 명령을 가린다 (`net::app_named`).
- 로봇은 기다리기만 한다 (9000). viz 가 `srf discover` 와 같은 UDP 알림으로 로봇을 찾아 붙는다.

```
./run-simulators.sh        # robot1 :9000 · robot2 :9001, 창 없이 (NAMES="a b" PORT0=9200 로 바꾼다)
./run-viz-web.sh           # http://localhost:8080/
./stop-simulator.sh
```

## 진행
- [x] ws 골격: 빌드 · 시뮬레이터 2대 · 앱 이름
- [ ] `publish(to)` (srf-engine): 특정 앱에게만 명령
- [ ] viz-web: 로봇 찾기 · 실행 중 연결 · 로봇별 상태 · 로봇 선택 · 표시 이름 · initialpose
