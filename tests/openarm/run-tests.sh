#!/usr/bin/env bash
# 시험을 빌드하고 돌린다. ROS 2 를 source 한 셸에서 (떠 있는 ROS 에는 붙지 않는다)
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
"$here/build.sh" tests
ROS_DOMAIN_ID=77 ROS_AUTOMATIC_DISCOVERY_RANGE=LOCALHOST exec "$here/build/openarm_tests"
