[English](nav.md) · 한국어

# 주행 동작: drive/turn, 벽 접근, 숨기

주행은 세 가지다.

- **drive/turn**: odom 으로 거리와 각도를 잰다.
- **approach**: 라이다로 벽 앞까지 간다.
- **hide**: costmap 과 nav2 로 벽 뒤에 숨는다.

"앞으로 1 m" 는 nav2 가 아니라 odom 제어다.

## 1. 소스

| 파일 | 역할 |
|---|---|
| [llm_input_node.cpp](../engine/nodes/llm_input/llm_input_node.cpp) | drive/turn 실행, `cmd_vel_nav` 발행 |
| [nav_behavior_node.cpp](../engine/nodes/nav_behavior/nav_behavior_node.cpp) | `nav/hide`, `nav/approach`, `nav/stop`, `nav/status` |
| [command_rules.cpp](../engine/nodes/llm_input/command_rules.cpp) | 문장을 drive 행동으로 바꾸는 규칙 |
| [engine.cpp](../engine/engine.cpp) | twist_mux → velocity_smoother → collision_monitor 조립 |
| [srf-nav](../../../libs/srf-nav/README.md) | planner, controller, bt_navigator, costmap 노드 |
| [costmap_node.hpp](../../../libs/srf-nav/include/srf_nav/nodes/costmap_node.hpp) | global/local costmap |

## 2. drive / turn

```text
"앞으로 1m"
  → command_rules: {"intent":"drive","direction":"forward","meters":1.0}
  → start_drive
    odom 시작점 저장
    cmd_vel_nav linear 0.15 m/s (drive_speed_)
    hypot(odom - start) >= 1.0 → 정지
  → llm/status done {distance: 1.01}
```

- `start_drive(id, meters, sign)`: sign 이 +1 이면 전진, -1 이면 후진. 거리는 0.05~5.0 m 로 자른다.
- `start_turn(id, "left" | "right", degrees)`: 각속도 ±0.8 rad/s. odom yaw 로 판정한다.
- 2초 동안 거리가 1 cm 또는 각도가 0.02 rad 늘지 않으면 `drive stalled (collision?)` 또는 `turn stalled (collision?)` 으로 실패한다.
- 제한 시간은 30초다.
- 문장 규칙의 기본값: 각도가 없으면 90°, 거리가 없으면 0.5 m.
- LLM 경로로 들어온 drive 에 `meters` 가 없으면 `drive에 meters가 없다` 로 실패한다.

토픽 흐름:

```text
cmd_vel_nav → twist_mux (priority 10) → velocity_smoother → collision_monitor → cmd_vel
```

텔레옵 `cmd_vel_teleop` 은 priority 100 이다.
충돌 모니터가 costmap 과 scan 으로 먼저 멈출 수 있다.

### 예시

아래는 문장과 파싱 결과의 예시다. 전체 목록은 [commands_KO.md](commands_KO.md) 에 있다.

| 명령 | 결과 |
|---|---|
| `앞으로 1m` | forward 1.0 |
| `전진 1미터` | forward 1.0 |
| `앞으로 가` | forward 0.5 |
| `직진` | forward 0.5 |
| `1m 앞으로` | forward 1.0 |
| `go forward 1 meter` | forward 1.0 |
| `move forward 50cm` | forward 0.5 |
| `앞으로 0.5m 이동` | forward 0.5 |
| `전진해` | forward 0.5 |
| `뒤로 0.5m` | backward 0.5 |
| `후진` | backward 0.5 |
| `뒤로 가` | backward 0.5 |
| `back up 30cm` | backward 0.3 |
| `왼쪽으로 90도` | left 90° |
| `좌회전` | left 90° |
| `오른쪽으로 45도` | right 45° |
| `우회전` | right 90° |
| `turn left 90` | left 90° |
| `turn right` | right 90° |
| `멈춰` | stop |

## 3. 벽 접근 (approach, 라이다)

`"앞에 보이는 벽까지 가까이 붙어"` → `nav/approach`.

```cpp
// nav_behavior_node.cpp
constexpr double kStopDistance = 0.28;  // 충돌 모니터가 먼저 멈출 수 있어서 여유를 둔다
constexpr double kCloseEnough = 0.35;   // 정체해도 이만큼 붙었으면 성공

// scan 에서 전방 ±0.35 rad 의 최소 거리 (front)
// front <= 0.28 → 정지, 성공
// 3초 정체 + front <= 0.35 → 성공 (충돌 모니터가 먼저 멈춘 경우)
// 3초 정체 + front > 0.35 → 실패 (approach stalled)
// 20초 제한 시간 → 실패 (approach timeout)
```

- `scan` 토픽의 전방 빔만 본다. 지도는 필요 없다.
- 차체와 충돌 모니터 때문에 실제로 멈추는 거리는 0.2~0.3 m 다.
- 전방 ±0.35 rad 안에 벽이 없으면 `전방 0.35rad 안에 벽/물체가 없다` 로 바로 실패한다.

### 예시

```text
"앞에 보이는 벽까지 가까이 붙어"
  → nav/approach accepted
  → nav/status approaching {front: 0.42}
  → nav/status approaching {front: 0.31}
  → nav/status done
```

## 4. 숨기 (hide, 벽 뒤로)

`"안 보이는 곳으로 숨어"` → `nav/hide`.

```cpp
// 1. 현재 위치: frame → base_link TF (조회 대기 0.5 s)
// 2. global costmap 의 free cell 후보: cost < 50, 거리 1.0~4.5 m
// 3. line_of_sight_blocked(): 후보까지 ray 가 cost >= 65 (벽이나 인플레이션) 를 지나면 가려진 곳
// 4. 가려진 free cell 을 NavigateToPose goal 로 보낸다
```

- costmap 이 없으면 `costmap이 없다 (지도/SLAM 필요)` 로 거부한다. 지도를 불러오거나 SLAM 으로 만든 뒤에 쓴다.
- nav2 planner 와 controller 가 costmap 과 scan 으로 충돌을 피한다.
- 목표는 벽 안이 아니라 free cell 이다. 벽에 붙는 곳이 아니라 가려지는 곳이다.
- `nav/status` 는 `navigating` (`remaining` 포함) 다음 `done` 또는 `error` 를 낸다.
- nav2 결과를 90초 기다린다. 그 안에 끝나지 않으면 실패다.
- 지도가 실제 월드와 어긋나면 replan 만 반복할 수 있다. 이때는 `정지` 로 취소한다 (`nav/stop`).

### 예시

```text
"안 보이는 곳으로 숨어"
  → nav/hide accepted
  → nav/status navigating {goal: [...], remaining: 3.2}
  → nav/status navigating {remaining: 1.1}
  → nav/status done
```

## 5. 지도와 위치 추정

- 지도 로드와 SLAM 시작은 Viz 에서 한다.
- 위치 추정 상태는 `slam: mode=<모드> ... localized=<yes|no>` 로 로그에 나온다. 모드는 `mapping` 또는 `idle` 이다 (`engine.cpp`).
- nav2 의 global costmap 토픽은 `global_costmap/costmap` (OccupancyGrid, latched) 이다.

지도가 없으면 hide 는 실패한다. approach 와 가까운 pick 은 지도 없이도 된다.

## 6. 디버깅

| 증상 | 볼 것 |
|---|---|
| drive 가 안 간다 | `llm/status` 의 `drive stalled`, collision_monitor 출력, `cmd_vel` |
| turn 이 안 돈다 | odom yaw, `turn stalled`, collision_monitor |
| approach 가 바로 실패 | `전방 0.35rad 안에 벽/물체가 없다`. 로봇을 벽 쪽으로 향하게 한다 |
| approach 가 멈춘다 | `front` 값, 0.28 과 0.35 임계값 |
| hide 가 거부 | `costmap이 없다`. 지도 로드나 SLAM 확인 |
| hide 가 계속 navigating | `remaining` 값, nav2 replan, 지도와 실제 위치가 맞는지 |
| hide 취소 | AI 패널의 `정지` → `nav/stop` |

## 7. 한계

- hide 는 지도 품질에 민감하다. 지도가 오래됐거나 위치 추정이 틀리면 "가려진 free cell" 이 실제로는 벽 뒤가 아닐 수 있다.
- approach 는 라이다만 본다. 유리, 낮은 턱, 구멍은 못 본다.
- drive/turn 은 odom 기준이다. 바퀴가 미끄러지면 거리와 각도가 어긋난다.
