#!/usr/bin/env bash
# 시나리오를 창으로 본다.   ./run-simulator.sh                  목록
#                          ./run-simulator.sh drone_walls      그 시나리오 (--speed 2 · --headless · --hold)
# ctest 로 전부 빠르게: ../run.sh simulator
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
"$here/build.sh" window
exec "$here/../build/simulator/simulator_scenario" "$@"
