[English](README.md) · 한국어

# openarm — ROS 2 의 두 팔을 srf 에서

ROS 2 로 도는 OpenArm (두 팔, 관절 일곱씩과 그리퍼) 을 srf 에서 본다. 팔 쪽은 손대지 않는다: 떠 있는 노드에 [ros2-bridge-srf](https://github.com/dooboostore-robotics/ros2-bridge-srf) 로 붙는다. 진짜 팔에서는 아직 안 돌렸다 (가짜 하드웨어만).

```mermaid
flowchart LR
  R["ROS 2: OpenArm<br/>robot_state_publisher ·<br/>joint_state_broadcaster"] -- "joint_states · tf · tf_static<br/>robot_description" --> B["bridge<br/>(srf App)"]
  B --> V["viz-web"]
```

## 돌리기

OpenArm 의 launch 가 떠 있어야 한다. 두 명령 모두 그것과 같은 셸에서 (`source <OpenArm 작업공간>/install/setup.bash`).

| 명령 | 하는 일 |
|---|---|
| `./run-bridge.sh` | ROS 2 에 붙는 App. 어디에 붙나: `configs/ros2.yaml` (도메인 99, 이 컴퓨터 안) |
| `./run-viz-web.sh` | 화면 http://localhost:8080/ |
| `./stop-bridge.sh` · `./stop-viz-web.sh` | 끈다 |

도메인은 셸의 `ROS_DOMAIN_ID` 가 아니라 설정 파일이 정한다: 셸에 남은 값 때문에 다른 로봇에 붙지 않는다.

## 알아 둘 것

- OpenArm 패널은 두 팔의 관절이 한계 사이 어디에 있는지 보여 주고, ROS 2 가 끊기면 알린다. 소스는 `viz/web/front/`, 빌드 결과는 `artifacts/viz/web/openarm.js`.
- 받기만 한다. 그 ROS 노드에는 발행 · 서비스 · 액션이 하나도 없다.
- 이 로봇에는 `base_link` 가 없고 뿌리가 `world` 다. 화면의 고정 좌표 `map` 을 그 자리에 둔다.
- 메시는 이 저장소에 없다. 화면이 ROS 2 에 깔린 `openarm_description` · `realsense2_description` 에서 읽는다. 겉모습 메시 (`.dae`) 는 못 읽어 충돌 메시 (STL) 로 그린다.
- OpenArm 이 꺼졌다 켜져도 다시 붙일 것은 없다.

## 시험용 가짜 팔

`tests/rig.launch.py` 는 OpenArm 의 launch 에서 RViz 와 MoveIt 을 뺀 것이고, 도메인 77 에서만, 언제나 가짜 하드웨어로 뜬다.

```bash
ros2 launch tests/rig.launch.py
./run-bridge.sh --ros2 ros2_rig
```
