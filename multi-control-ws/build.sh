#!/usr/bin/env bash
# 이 ws 빌드의 단일 진입점 (recycling-ws/build.sh 와 같은 꼴). 실행 스크립트 (run-*.sh) 가 먼저 불러 최신 바이너리를 보장한다.
#   ./build.sh              전부
#   ./build.sh simulator    multi_control_simulator (Qt)
#   ./build.sh viz-web      multi_control_viz_web
#   JOBS=N  빌드 병렬 수 (기본 nproc)
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
build="$here/build"
case "${1:-all}" in
  simulator) targets="multi_control_simulator" ;;
  viz-web) targets="multi_control_viz_web" ;;
  all) targets="multi_control_simulator multi_control_viz_web" ;;
  *) echo "usage: ./build.sh [simulator|viz-web|all]" >&2; exit 2 ;;
esac
cmake -S "$here" -B "$build" -DCMAKE_BUILD_TYPE=Release > /dev/null
# shellcheck disable=SC2086
cmake --build "$build" -j"${JOBS:-$(nproc)}" --target $targets
