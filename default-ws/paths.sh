#!/usr/bin/env bash
# Shared build/run paths for srf_default_ws scripts.
# Linux(Pi/PC) keeps the existing build/ directories; macOS uses build-mac/
# because the repo's srf/build may be a Linux/Docker CMake cache.
SRF_DEFAULT_WS_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
SRF_DEFAULT_WS_ROOT="$(cd "$SRF_DEFAULT_WS_DIR/.." && pwd)"
if [ "$(uname -s)" = "Darwin" ]; then
  SRF_BUILD_DIR="${SRF_BUILD_DIR:-$SRF_DEFAULT_WS_ROOT/srf-libs/srf/build-mac}"
  SRF_DEFAULT_WS_BUILD_DIR="${SRF_DEFAULT_WS_BUILD_DIR:-$SRF_DEFAULT_WS_DIR/build-mac}"
else
  SRF_BUILD_DIR="${SRF_BUILD_DIR:-$SRF_DEFAULT_WS_ROOT/srf-libs/srf/build}"
  SRF_DEFAULT_WS_BUILD_DIR="${SRF_DEFAULT_WS_BUILD_DIR:-$SRF_DEFAULT_WS_DIR/build}"
fi
export SRF_DEFAULT_WS_ROOT SRF_DEFAULT_WS_DIR SRF_BUILD_DIR SRF_DEFAULT_WS_BUILD_DIR
# Qt viewer 가 URDF 의 package:// 메시를 찾는 곳 (srf-viz 의 SRF_MESH_PATH, ':' 로 여러 개)
export SRF_MESH_PATH="${SRF_MESH_PATH:-$SRF_DEFAULT_WS_DIR/engine/description:$SRF_DEFAULT_WS_DIR/simulator/robot}"

# Wait until a local TCP port accepts connections. macOS bash 3.2 has no /dev/tcp.
wait_tcp() {
  local port="$1"
  local attempts="${2:-30}"
  local i=0
  while [ "$i" -lt "$attempts" ]; do
    if command -v nc >/dev/null 2>&1 && nc -z 127.0.0.1 "$port" >/dev/null 2>&1; then
      return 0
    fi
    i=$((i + 1))
    sleep 0.2
  done
  return 1
}
