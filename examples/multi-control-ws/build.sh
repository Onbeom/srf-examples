#!/usr/bin/env bash
# 이 ws 빌드의 단일 진입점 (recycling-ws/build.sh 와 같은 꼴). 실행 스크립트 (run-*.sh) 가 먼저 불러 최신 바이너리를 보장한다.
#   ./build.sh              전부 (시뮬레이터 + 웹 viz)
#   ./build.sh simulator    multi_control_simulator (Qt)
#   ./build.sh viz-web      multi_control_viz_web
#   ./build.sh viz-qt       multi_control_viz_qt  (Qt viz — 켜면 빌드 폴더에 남는다)
#   ./build.sh viz-tui      multi_control_viz_tui (터미널 viz)
#   JOBS=N  빌드 병렬 수 (기본 nproc)   BUILD_DIR=<폴더> (기본 ./build)
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
build="${BUILD_DIR:-$here/build}"
opts=()
case "${1:-all}" in
  simulator) targets="multi_control_simulator" ;;
  viz-web) targets="multi_control_viz_web" ;;
  viz-qt) targets="multi_control_viz_qt"; opts+=(-DMULTI_CONTROL_BUILD_VIZ_QT=ON) ;;
  viz-tui) targets="multi_control_viz_tui"; opts+=(-DMULTI_CONTROL_BUILD_VIZ_TUI=ON) ;;
  all) targets="multi_control_simulator multi_control_viz_web" ;;
  *) echo "usage: ./build.sh [simulator|viz-web|viz-qt|viz-tui|all]" >&2; exit 2 ;;
esac
cmake -S "$here" -B "$build" -DCMAKE_BUILD_TYPE=Release ${opts[@]+"${opts[@]}"} > /dev/null
# shellcheck disable=SC2086
cmake --build "$build" -j"${JOBS:-$(nproc)}" --target $targets
