#!/usr/bin/env bash
# 이 ws 의 웹 Viz 를 서버로 띄운다 → http://localhost:8080/
#   로봇이 이 PC 의 피어 포트 (기본 9100) 로 붙어 온다 — 로봇의 run.sh 가 SRF_VIZ_SERVER=<이 PC>:9100 으로 붙는다 (꺼졌다 켜져도 1초마다 다시 붙는다)
#   PEER_PORT=9100 WEB_PORT=8080 ./run-viz-web.sh
#   ROBOT=호스트:포트 ./run-viz-web.sh    (선택) 이 PC 가 로봇 한 대에 먼저 붙는다 — 시뮬레이터 확인용
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
build="$here/build"
"$here/build.sh" viz-web
echo "[run-viz-web] http://localhost:${WEB_PORT:-8080}/  (peer port ${PEER_PORT:-9100}${ROBOT:+, robot $ROBOT})"
exec "$build/multi_control_viz_web" ${ROBOT:+--robot "$ROBOT"} --port "${WEB_PORT:-8080}" --bind "${BIND:-0.0.0.0}" --peer-port "${PEER_PORT:-9100}" "$@"
