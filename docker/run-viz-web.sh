#!/usr/bin/env bash
# default-ws 로봇 엔진 (가짜 하드웨어) 과 웹 게이트웨이를 한 컨테이너에서 띄운다.
# 브라우저: http://localhost:8080/
# 빌드는 컨테이너 안 /tmp 에 한다 (호스트의 build-mac/ build/ 와 섞이지 않게).
set -euo pipefail
export SRF_BUILD_DIR=/tmp/srf-build
export SRF_DEFAULT_WS_BUILD_DIR=/tmp/default-ws-build
cd /workspace/default-ws
echo "[viz-web] build robot engine + web viewer..."
./build.sh robot >/tmp/build-robot.log 2>&1 || { tail -30 /tmp/build-robot.log; exit 1; }
./build.sh viz-web >/tmp/build-viz-web.log 2>&1 || { tail -30 /tmp/build-viz-web.log; exit 1; }
echo "[viz-web] robot + gateway"
"$SRF_DEFAULT_WS_BUILD_DIR/srf_default_ws_real" --opencr /dev/null --no-lidar --port 9000 >/tmp/srf_default_ws_real.log 2>&1 &
sleep 2
exec "$SRF_BUILD_DIR/viz/web/srf_default_ws_viz_web" --robot 127.0.0.1:9000 --port 8080
