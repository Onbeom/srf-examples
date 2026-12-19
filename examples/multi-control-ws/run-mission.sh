#!/usr/bin/env bash
# lessons 21 미션: 경기장 (arena) 에 waffle1 ~ waffle4 를 출발점 H1 ~ H4 에 세운 시뮬레이터 하나 (창). viz 중앙 서버 (./run-viz-web.sh) 를 먼저 띄운다.
#   viz 의 Fleet · 미션 패널: 로봇이 붙으면 공유 지도를 받아 준비 → 계획 보기 · 시작 (keep / reassign, 인계 초)
#   ./run-mission.sh [--headless]
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
# 출발점 (레슨 graph.yaml 의 home1 ~ 4) · 방향 (H1 · H3 동쪽, H2 · H4 서쪽)
ROBOTS="waffle1:turtlebot@0.26;2.44;0,waffle2:turtlebot@3.878;2.59;3.14159,waffle3:turtlebot@0.26;0.471;0,waffle4:turtlebot@3.878;0.621;3.14159" \
  exec "$here/run-simulators.sh" --world arena "$@"
