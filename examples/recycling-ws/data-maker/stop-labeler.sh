#!/usr/bin/env bash
# 라벨러(data-studio) 정지. --port N 도 받는다.
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
exec "$here/../../../libs/data-studio/stop.sh" "$@"
