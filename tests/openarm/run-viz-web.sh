#!/usr/bin/env bash
# 웹 화면 → http://localhost:8080/   ./run-bridge.sh 에 붙는다. SERVER=127.0.0.1:9000 WEB_PORT=8080
#   로봇의 메시는 복사해 두지 않는다: ROS 2 에 깔린 패키지에서 읽으므로 OpenArm 을 띄운 것과 같은 셸 (install/setup.bash 를 source 한) 에서 부른다
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
"$here/build.sh" viz-web
mkdir -p "$here/artifacts"
config="$here/artifacts/viz_web.yaml"  # app.yaml + 메시가 있는 자리
{
  echo "extends: ../configs/app.yaml"
  echo "configs:"
  echo "  ros2: ../configs/ros2.yaml"  # 경로는 이 파일 기준으로 읽힌다
  echo "packages:"
  for package in openarm_description realsense2_description; do
    if share=$(ros2 pkg prefix --share "$package" 2>/dev/null); then
      echo "  $package: \"$share\""
    else
      echo "[run-viz-web] ROS 2 package '$package' not found in this shell: its meshes are drawn as boxes" >&2
      echo "  $package: \"\""
    fi
  done
} > "$config"
echo "[run-viz-web] http://localhost:${WEB_PORT:-8080}/  (server ${SERVER:-127.0.0.1:9000})"
exec "$here/build/viz_web" --config "$config" --server "${SERVER:-127.0.0.1:9000}" --port "${WEB_PORT:-8080}" "$@"
