#!/usr/bin/env bash
# ROS 2 의 OpenArm 과 srf 를 잇는다. ROS 2 를 source 한 셸에서.   ./run-bridge.sh [--ros2 ros2_rig] [--bind 0.0.0.0]   PORT=9000
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
"$here/build.sh" bridge
exec "$here/build/bridge" --config "$here/configs/app.yaml" --port "${PORT:-9000}" "$@"
