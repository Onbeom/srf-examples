#!/usr/bin/env bash
# 아이폰 두 대를 와이파이로 받는다 (SensorStream 앱). 폰마다 포트가 다르다: configs/phones.yaml. 이어서 ./run-viz-web.sh 의 iPhone 탭에서 본다.   PORT=9020
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
"$here/build.sh" phones
echo "[run-phones] address of this computer: $(hostname -I 2>/dev/null || ipconfig getifaddr en0)"
exec "$here/build/phones" --config "$here/configs/app.yaml" --port "${PORT:-9020}" "$@"
