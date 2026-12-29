#!/usr/bin/env bash
# 이 프로젝트 빌드의 단일 진입점. 실행 스크립트가 먼저 부른다.
#   ./build.sh [all|robot|simulator|phones|viz-web|move|lifecycle|tests]     JOBS=N 병렬 수.
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
case "${1:-all}" in
  simulator) targets="simulator" ;;
  robot) targets="robot" ;;
  phones) targets="phones" ;;
  viz-web) targets="viz_web" ;;
  move) targets="move" ;;
  lifecycle) targets="lifecycle" ;;
  tests) targets="openarm_tests" ;;
  all) targets="robot simulator phones viz_web move lifecycle openarm_tests" ;;
  *) echo "usage: ./build.sh [all|robot|simulator|phones|viz-web|move|lifecycle|tests]" >&2; exit 2 ;;
esac
cmake -S "$here" -B "$here/build" -DCMAKE_BUILD_TYPE=Release > /dev/null
# shellcheck disable=SC2086
cmake --build "$here/build" -j"${JOBS:-$(sysctl -n hw.ncpu 2>/dev/null || nproc)}" --target $targets
