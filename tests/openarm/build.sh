#!/usr/bin/env bash
# 이 프로젝트 빌드의 단일 진입점. 실행 스크립트가 먼저 부른다.
#   ./build.sh [all|bridge|viz-web]     JOBS=N 병렬 수.   bridge 는 ROS 2 를 source 한 셸에서 (source /opt/ros/<이름>/setup.bash)
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
case "${1:-all}" in
  bridge) targets="bridge" ;;
  viz-web) targets="viz_web" ;;
  all) targets="bridge viz_web" ;;
  *) echo "usage: ./build.sh [all|bridge|viz-web]" >&2; exit 2 ;;
esac
if [ "$targets" != viz_web ] && [ -z "${ROS_DISTRO:-}" ]; then
  echo "[build] ROS 2 is not in this shell. First: source /opt/ros/<name>/setup.bash" >&2
  exit 1
fi
cmake -S "$here" -B "$here/build" -DCMAKE_BUILD_TYPE=Release > /dev/null
# shellcheck disable=SC2086
cmake --build "$here/build" -j"${JOBS:-$(sysctl -n hw.ncpu 2>/dev/null || nproc)}" --target $targets
