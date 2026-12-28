#!/usr/bin/env bash
# 시뮬레이터: 물리 속의 OpenArm v1.0. 이어서 ./run-viz-web.sh 로 본다.   PORT=9000
#   로봇의 몸은 ROS 2 에 깔린 openarm_description 에서 읽는다 (make-config.sh). ROS 노드는 띄우지 않는다
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
"$here/build.sh" simulator
"$here/make-config.sh" "$here/artifacts/simulator.yaml"
exec "$here/build/simulator" --config "$here/artifacts/simulator.yaml" --world "$here/configs/worlds/stand.yaml" --port "${PORT:-9000}" "$@"
