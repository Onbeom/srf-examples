#!/usr/bin/env bash
# The app on the robot.   ./run-real.sh [--lidar /dev/ttyUSB0]     PORT=9000     Ctrl-C stops it
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
"$here/build.sh" real
exec "$here/build/my_app_real" --config "$here/configs/app.yaml" --artifacts "$here/artifacts" --port "${PORT:-9000}" "$@"
