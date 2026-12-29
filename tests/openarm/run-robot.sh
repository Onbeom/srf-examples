#!/usr/bin/env bash
# 진짜 OpenArm 을 CAN 으로. 이어서 ./run-viz-web.sh 로 본다.   PORT=9000
#   ./run-robot.sh --read-only   관절만 읽는다. 모터를 켜지 않는다: 새 팔 · 새 배선이면 이것부터
#   ./run-robot.sh               두 팔이 지금 자세로 힘을 준다. 끄면 (Ctrl-C) 힘이 풀려 떨어진다
#   먼저 CAN 을 올린다 (configs/arms.yaml 의 can). 로봇의 몸은 ROS 2 에 깔린 openarm_description 에서 읽는다 (make-config.sh)
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
"$here/build.sh" robot
"$here/make-config.sh" "$here/artifacts/robot.yaml"
exec "$here/build/robot" --config "$here/artifacts/robot.yaml" --port "${PORT:-9000}" "$@"
