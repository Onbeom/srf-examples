#!/usr/bin/env bash
# 이 ws 의 터미널 Viz — 로봇 (시뮬레이터 · 실기) 에 바로 붙는다. --robot 을 여러 번 주면 여러 대.
#   ./run-viz-tui.sh                                   로봇 하나 127.0.0.1:9000
#   ROBOTS="127.0.0.1:9000 127.0.0.1:9001" ./run-viz-tui.sh   (./run-simulators.sh 의 robot1 · robot2)
#   ./run-viz-tui.sh --robot pak.local:9000 --robot pa23.local:9000
#   엔진 로그: /tmp/srf_viz_tui.log
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
build="${BUILD_DIR:-$here/build}"
"$here/build.sh" viz-tui
args=()
for robot in ${ROBOTS:-}; do args+=(--robot "$robot"); done
[[ ${#args[@]} -eq 0 && " $* " != *" --robot "* ]] && args+=(--robot 127.0.0.1:9000)
exec "$build/multi_control_viz_tui" ${args[@]+"${args[@]}"} "$@"
