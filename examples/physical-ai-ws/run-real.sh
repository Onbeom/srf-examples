#!/usr/bin/env bash
# 실기 app (로봇 위에서). 로봇마다 설정이 따로다: artifacts/<이름>/configs/app.yaml
#   ./run-real.sh follower        ./run-real.sh leader --no-lidar      PORT=9000      끝내기: Ctrl-C 또는 ./stop-real.sh
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
name="${1:?usage: ./run-real.sh <이름: leader | follower> [인자…]}"; shift
"$here/build.sh" real
exec "$here/build/physical_ai_robot" --name "$name" --config "$here/artifacts/$name/configs/app.yaml" --port "${PORT:-9000}" "$@"
