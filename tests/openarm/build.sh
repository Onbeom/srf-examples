#!/usr/bin/env bash
# 이 프로젝트 빌드의 단일 진입점. 실행 스크립트가 먼저 부른다.
#   ./build.sh [all|simulator|bridge|viz-web|move|tests]     JOBS=N 병렬 수.   bridge · tests 는 ROS 2 를 source 한 셸에서 (source /opt/ros/<이름>/setup.bash)
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
case "${1:-all}" in
  simulator) targets="simulator" ;;
  bridge) targets="bridge" ;;
  viz-web) targets="viz_web" ;;
  move) targets="move" ;;
  tests) targets="openarm_tests" ;;
  all) targets="simulator bridge viz_web move openarm_tests" ;;
  *) echo "usage: ./build.sh [all|simulator|bridge|viz-web|move|tests]" >&2; exit 2 ;;
esac
if [[ "$targets" == *bridge* || "$targets" == *tests* ]] && [ -z "${ROS_DISTRO:-}" ]; then
  echo "[build] ROS 2 is not in this shell. First: source /opt/ros/<name>/setup.bash" >&2
  exit 1
fi
cmake -S "$here" -B "$here/build" -DCMAKE_BUILD_TYPE=Release > /dev/null
# shellcheck disable=SC2086
cmake --build "$here/build" -j"${JOBS:-$(sysctl -n hw.ncpu 2>/dev/null || nproc)}" --target $targets
