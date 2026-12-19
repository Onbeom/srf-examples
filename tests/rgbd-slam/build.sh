#!/usr/bin/env bash
# 이 ws 빌드의 단일 진입점 (examples/recycling-ws/build.sh 와 같은 꼴). 실행 스크립트 (run-*.sh · sim.sh) 가 먼저 불러 최신 바이너리를 보장한다.
#   ./build.sh              전부
#   ./build.sh simulator    rgbd_slam_simulator (Qt)
#   ./build.sh viz-web      rgbd_slam_viz_web
#   ./build.sh tests        rgbd_slam (ctest) + rgbd_slam_walk_check
#   JOBS=N  빌드 병렬 수 (기본 nproc)
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
build="$here/../build"
case "${1:-all}" in
  simulator) targets="rgbd_slam_simulator" ;;
  viz-web) targets="rgbd_slam_viz_web" ;;
  tests) targets="rgbd_slam rgbd_slam_walk_check" ;;
  all) targets="rgbd_slam_simulator rgbd_slam_viz_web rgbd_slam rgbd_slam_walk_check" ;;
  *) echo "usage: ./build.sh [simulator|viz-web|tests|all]" >&2; exit 2 ;;
esac
cmake -S "$here/.." -B "$build" -DCMAKE_BUILD_TYPE=Release > /dev/null
# shellcheck disable=SC2086
cmake --build "$build" -j"${JOBS:-$(nproc)}" --target $targets
