#!/usr/bin/env bash
# 시뮬레이터 로봇 2대를 창 없이 띄운다 (포트 9000 · 9001). 각 앱 이름이 로봇 이름이다 — 실기에서는 호스트명 ($HOSTNAME).
#   ./run-simulators.sh                  robot1 (9000) · robot2 (9001)
#   NAMES="a b" PORT0=9100 ./run-simulators.sh
# 실기 로봇처럼 viz 서버 (기본 이 PC 의 :9100 — ./run-viz-web.sh) 로 붙어 간다. SRF_VIZ_SERVER= 로 비우면 안 붙는다.  끝내기: ./stop-simulator.sh
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
"$here/build.sh" simulator
mkdir -p "$here/artifacts/logs"
port="${PORT0:-9000}"
export SRF_VIZ_SERVER="${SRF_VIZ_SERVER-127.0.0.1:9100}"
for name in ${NAMES:-robot1 robot2}; do
  setsid "$here/build/multi_control_simulator" --headless --name "$name" --port "$port" --maps "$here/artifacts/maps" "$@" \
    > "$here/artifacts/logs/$name.log" 2>&1 < /dev/null &
  echo "[run-simulators] $name → :$port (log artifacts/logs/$name.log)"
  port=$((port + 1))
done
