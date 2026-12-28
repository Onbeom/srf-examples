[English](README.md) · 한국어

# openarm — OpenArm 두 팔을 srf 에서

OpenArm (두 팔, 관절 일곱씩과 그리퍼) 을 srf 에서 보고 손으로 움직여 본다: [시뮬레이터에서](#시뮬레이터에서-돌리기), 또는 ROS 2 로 도는 것을. ROS 2 의 팔 쪽은 손대지 않는다: 떠 있는 노드에 [ros2-bridge-srf](https://github.com/dooboostore-robotics/ros2-bridge-srf) 로 붙는다. 진짜 팔에서는 아직 안 돌렸다 (가짜 하드웨어만).

```mermaid
flowchart LR
  R["ROS 2: OpenArm<br/>robot_state_publisher ·<br/>joint_state_broadcaster"] -- "joint_states · tf · tf_static<br/>robot_description" --> B["bridge<br/>(srf App)"]
  B --> V["viz-web"]
  M["move"] -- "목표 (commands: true)" --> B
  B -- "follow_joint_trajectory" --> R
```

## 시뮬레이터에서 돌리기

팔도 ROS 노드도 없이: OpenArm v1.0 이 [srf-simulator](https://github.com/dooboostore-robotics/srf-simulator) 의 물리 속에 서 있고 [openarm-srf](https://github.com/dooboostore-robotics/openarm-srf) 가 움직인다. 로봇의 몸은 ROS 2 에 깔린 `openarm_description` 에서 읽으므로 `source <OpenArm 작업공간>/install/setup.bash` 한 셸에서 부른다.

```bash
./run-simulator.sh   # PORT=9000. 다리가 그 포트를 쓰고 있으면 PORT=9010, 화면에는 SERVER=127.0.0.1:9010
./run-viz-web.sh     # http://localhost:8080/
./stop-simulator.sh
```

화면은 ROS 2 때와 같다 ([팔 움직이기](#팔-움직이기)). 시뮬레이터는 E-STOP 도 받는다: 오른쪽 위 대상 메뉴에 **E-PAUSE** 와 **E-STOP** 이 있고, 켜진 단추를 1 초 누르면 풀린다. E-STOP 뒤에는 팔이 떨어진다.

- 모터의 세기는 제조사 드라이버의 값이고 중력 보상이 없다: 팔이 목표보다 몇 도, 손끝은 몇 cm 아래에 선다.
- `configs/arms.yaml`: 제어기 · 빠르기 한계 · 손끝. `configs/robots/openarm_v1.yaml`: 모터. `configs/worlds/stand.yaml`: 둘레에 있는 것.

## ROS 2 에 붙여 돌리기

OpenArm 의 launch 가 떠 있어야 한다. 두 명령 모두 그것과 같은 셸에서 (`source <OpenArm 작업공간>/install/setup.bash`).

| 명령 | 하는 일 |
|---|---|
| `./run-bridge.sh` | ROS 2 에 붙는 App. 어디에 붙나: `configs/ros2.yaml` (도메인 99, 이 컴퓨터 안) |
| `./run-viz-web.sh` | 화면 http://localhost:8080/ |
| `./stop-bridge.sh` · `./stop-viz-web.sh` | 끈다 |

도메인은 셸의 `ROS_DOMAIN_ID` 가 아니라 설정 파일이 정한다: 셸에 남은 값 때문에 다른 로봇에 붙지 않는다.

## 알아 둘 것

- OpenArm 패널은 두 팔의 관절이 한계 사이 어디에 있는지 보여 주고, 값이 끊기면 알리고, 명령이 켜져 있으면 관절을 움직인다. 소스는 `viz/web/front/`, 빌드 결과는 `artifacts/viz/web/openarm.js`.
- 토픽은 받기만 한다. ROS 로 내는 토픽은 없다.
- 이 로봇에는 `base_link` 가 없고 뿌리가 `world` 다. 화면의 고정 좌표 `map` 을 그 자리에 둔다.
- 메시는 이 저장소에 없다. 화면이 ROS 2 에 깔린 `openarm_description` · `realsense2_description` 에서 읽는다. 겉모습 메시 (`.dae`) 가 커서 화면을 연 뒤 몇 초 있어야 팔이 다 나온다.
- OpenArm 이 꺼졌다 켜져도 다시 붙일 것은 없다. `joint_states` 가 안 오는 동안 화면의 Diagnostics 에 `ros2` 가 오류로 뜬다. 그림의 팔은 마지막 자세 그대로 있다.

## 팔 움직이기

가짜 팔만 움직인다: `robot_description` 의 `ros2_control` 이 모두 `mock_components/GenericSystem` 이 아니면 다리가 모든 목표를 거절하고, 그런 것을 한 번 본 뒤에는 다시 켤 때까지 거절한다.

```bash
./run-bridge.sh --ros2 ros2_fake   # 떠 있는 OpenArm (도메인 99) 에 명령을 켠다
./run-viz-web.sh
```

http://localhost:8080/ 의 OpenArm 패널에서 **팔 움직이기**를 켜고 슬라이더를 끈다. 팔은 0.5 rad/s (손가락 0.05 m/s) 로 슬라이더까지 간다. **팔 멈추기**는 이 다리로 간 목표를 모두 취소한다. 움직이는 화면은 하나이고, 새로 켠 화면이 가져간다. 화면이 닫히거나 죽으면 팔은 0.5 초 안에 선다.

가운데 **OpenArm** 탭에서는 손끝을 끌어서 움직인다. 팔마다 TCP 에 손잡이가 있다. 공을 끌면 옮기고, 화살표는 한 축으로만, 고리는 돌린다. 비쳐 보이는 팔이 관절이 갈 자리이고, 빨간색이면 닿지 않는 곳이다. 놓아도 팔은 안 움직인다. [srf-manipulation](https://github.com/dooboostore-robotics/srf-manipulation) 이 거기까지의 궤적을 세우고, 아래 칸이 그것을 보여 준다: 노란 선이 손끝의 길이고 비쳐 보이는 팔이 그 길을 간다. **실행**을 눌러야 (**팔 움직이기**가 켜져 있어야 한다) 팔이 간다. **방법**은 직선 (안 되면 관절 길) 이나 관절 길이다.

- 계획은 화면 프로그램 안에서 한다: `configs/arms.yaml` 의 `tips` 에 적은 팔마다 계획 노드 하나. 목표의 관절값은 화면이 구한다 (`viz/web/front/ik.ts`).
- 가는 동안 화면이 살아 있다고 자꾸 알린다. 0.5 초 동안 알림이 없으면 궤적을 취소한다. 브라우저는 가려진 탭의 알림을 늦추므로 **다른 탭으로 가도 팔이 선다**.
- 가짜 팔에서 잰, 설 때까지의 시간: **팔 멈추기** 0.02 초, 화면을 닫음 0.5 초, 화면 프로그램이 `kill -9` 로 죽음 0.1 초.
- **충돌은 확인하지 않는다** (다른 팔과의 충돌도).

`./run-bridge.sh` 만 부르면 받기만 한다 (`configs/ros2.yaml` 의 `commands: false`). `commands: true` 면 제어기마다 액션 `<제어기>/follow_joint_trajectory` 를 하나씩 열고 목표 · 취소 · 결과를 잇는다. 명령줄에서는:

```bash
./run-move.sh --controller left_joint_trajectory_controller --time 3 openarm_left_joint4=1.0
```

명령이 켜져 있는데 네트워크에 이어져 있고 (`--bind` 가 127.0.0.1 이 아니거나 `network.servers` 가 있다) `network.security` 가 꺼져 있으면 다리는 켜지지 않는다: 누구나 팔을 움직일 수 있기 때문이다.

그 팔의 나머지 관절은 있던 자리에 둔다. Ctrl-C 는 팔을 세운다.

목표를 ROS 로 보내기 전에 다리가 보고 (`engine/arm_guard`), 다음이면 까닭과 함께 보내지 않는다.

- 그 제어기의 관절이 아니거나 숫자가 아닌 값이 있다
- 관절이 한계 (URDF) 를 벗어나거나 `limits` 보다 빠르다 (1 rad/s, 그리퍼 0.1 m/s)
- 지금 자세에서 시작하지 않거나, 팔이 1 초 동안 자세를 알리지 않았다

부딪힘은 **안 본다**: 몸통, 책상, 다른 팔.

| 무슨 일 | 팔은 |
|---|---|
| `run-move.sh` 를 Ctrl-C 로 끄거나, 죽거나, 연결이 끊긴다 | 선다 |
| 다리를 끈다 (Ctrl-C, `./stop-bridge.sh`) | 여기서 보낸 것만 선다. 다른 프로그램이 보낸 목표는 그대로 간다 |
| 다리가 `kill -9` 로 죽거나 컴퓨터가 멎는다 | **보낸 궤적의 끝까지 간다** |

연결이 닫히지 않은 채 망만 끊기면 연결의 시간 제한이 지나야 안다. 비상 정지가 아니다.

## 시험용 가짜 팔

`tests/rig.launch.py` 는 OpenArm 의 launch 에서 RViz 와 MoveIt 을 뺀 것이고, 도메인 77 에서만, 언제나 가짜 하드웨어로 뜬다.

```bash
ros2 launch tests/rig.launch.py
./run-bridge.sh --ros2 ros2_rig   # 여기서는 명령이 켜져 있다
```

`./run-tests.sh` 는 문지기의 시험을 돌린다. 팔은 없어도 된다.
