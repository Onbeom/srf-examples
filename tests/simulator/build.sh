#!/usr/bin/env bash
# 이 시험 프로젝트의 단일 진입점 (실행 스크립트가 먼저 불러 최신 바이너리를 보장한다).
#   ./build.sh            전부        ./build.sh tests    simulator_scenarios (ctest)        ./build.sh window    simulator_scenario (Qt 창)
#   ./build.sh urdf       generate_mobile_manipulator_urdf (시뮬레이터 몸 → artifacts/urdf/mobile_manipulator.urdf 생성기)
#   JOBS=N  빌드 병렬 수 (기본 CPU 수)
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
build="$here/../build"
case "${1:-all}" in
  tests) targets="simulator_scenarios" ;;
  window) targets="simulator_scenario" ;;
  urdf) targets="generate_mobile_manipulator_urdf" ;;
  all) targets="simulator_scenarios simulator_scenario generate_mobile_manipulator_urdf" ;;
  *) echo "usage: ./build.sh [tests|window|urdf|all]" >&2; exit 2 ;;
esac
cmake -S "$here/.." -B "$build" -DCMAKE_BUILD_TYPE=Release > /dev/null
# shellcheck disable=SC2086
cmake --build "$build" -j"${JOBS:-$(sysctl -n hw.ncpu 2>/dev/null || nproc)}" --target $targets
