#!/usr/bin/env bash
# The one way to build. The run scripts call it first.   ./build.sh [all|real|simulator|viz-web]     JOBS=N
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
case "${1:-all}" in
  real) targets="my_app_real" ;;
  simulator) targets="my_app_simulator" ;;
  viz-web) targets="my_app_viz_web" ;;
  all) targets="my_app_real my_app_simulator my_app_viz_web srf_cli" ;;
  *) echo "usage: ./build.sh [all|real|simulator|viz-web]" >&2; exit 2 ;;
esac
cmake -S "$here" -B "$here/build" -DCMAKE_BUILD_TYPE=Release > /dev/null
# shellcheck disable=SC2086
cmake --build "$here/build" -j"${JOBS:-$(sysctl -n hw.ncpu 2>/dev/null || nproc)}" --target $targets
