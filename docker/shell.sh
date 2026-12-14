#!/usr/bin/env bash
# 컨테이너 셸에 들어간다. srf-examples 가 /workspace 에 그대로 마운트되어 있다 (작업 폴더 /workspace/srf-libs/srf).
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
docker compose -f "$here/docker-compose.yml" run --rm srf bash
