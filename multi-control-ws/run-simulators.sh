#!/usr/bin/env bash
# 시뮬레이터 로봇 2대를 창 없이 띄운다 (포트 9000 · 9001). 각 앱 이름이 로봇 이름이다 — 실기에서는 호스트명 ($HOSTNAME).
#   ./run-simulators.sh                  robot1 (9000) · robot2 (9001)
#   NAMES="a b" PORT0=9100 ./run-simulators.sh
# viz 는 ./run-viz-web.sh 로 띄워 '로봇 찾기' 로 둘을 붙인다.  끝내기: ./stop-simulator.sh
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
"$here/build.sh" simulator
mkdir -p "$here/artifacts/logs"
port="${PORT0:-9000}"
for name in ${NAMES:-robot1 robot2}; do
  setsid "$here/build/multi_control_simulator" --headless --name "$name" --port "$port" --maps "$here/artifacts/maps" "$@" \
    > "$here/artifacts/logs/$name.log" 2>&1 < /dev/null &
  echo "[run-simulators] $name → :$port (log artifacts/logs/$name.log)"
  port=$((port + 1))
done
