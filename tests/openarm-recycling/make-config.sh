#!/usr/bin/env bash
# 이 컴퓨터의 설정 파일을 만든다: app.yaml + 로봇의 몸이 있는 자리 + 받침대 위에 세운 URDF
#   ./make-config.sh --urdf arm.urdf --package openarm_description=DIR --package openarm_bimanual_moveit_config=DIR [--package realsense2_description=DIR]
#   팔의 URDF 와 메시는 이 저장소에 없다: ROS 2 의 openarm_description 에서 온다. 만든 것은 artifacts/ 에 (git 에 안 들어간다)
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
stand=0.52  # m: 받침대의 높이. configs/worlds/line.yaml 의 stand_* 와 같아야 한다
urdf="" packages=()
while [ $# -gt 0 ]; do
  case "$1" in
    --urdf) urdf="$2"; shift 2 ;;
    --package) packages+=("$2"); shift 2 ;;
    *) echo "usage: ./make-config.sh --urdf FILE --package NAME=DIR ..." >&2; exit 2 ;;
  esac
done
[ -f "$urdf" ] || { echo "[make-config] no such URDF: '$urdf'" >&2; exit 2; }
out="$here/artifacts/openarm_v1_description/urdf"
mkdir -p "$out"
awk -v z="$stand" '/<joint name="openarm_body_world_joint"/ {inside = 1} inside && /<origin/ {sub(/xyz="[^"]*"/, "xyz=\"0 0 " z "\""); done = 1} /<\/joint>/ {inside = 0} {print} END {exit !done}' "$urdf" > "$out/openarm_v1.urdf" \
  || { echo "[make-config] $urdf has no joint openarm_body_world_joint with an origin" >&2; exit 1; }
{
  echo "extends: ../configs/app.yaml"
  echo "configs:"  # 경로는 이 파일 기준으로 읽힌다
  echo "  arms: ../../../examples/openarm/configs/arms.yaml"
  echo "  line: ../configs/line.yaml"
  echo "packages:"
  for package in "${packages[@]}"; do echo "  ${package%%=*}: \"${package#*=}\""; done
  echo "  openarm_v1_description: ./openarm_v1_description"
} > "$here/artifacts/app.yaml"
