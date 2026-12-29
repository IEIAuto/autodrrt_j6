#!/bin/bash

set -euo pipefail

PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
RSLIDAR_LAUNCH="${RSLIDAR_LAUNCH:-start.py}"
RSLIDAR_SETUP="${PROJECT_ROOT}/driver/lidar/install/setup.bash"

# shellcheck disable=SC1091
AUTODRRT_MIDDLEWARE_STACK=ros2 source "${PROJECT_ROOT}/middleware/start_middleware.sh"

if [ ! -f "${RSLIDAR_SETUP}" ]; then
  echo "[lidar] missing driver setup: ${RSLIDAR_SETUP}" >&2
  exit 1
fi

# shellcheck disable=SC1090
source "${RSLIDAR_SETUP}"

if ! command -v ros2 >/dev/null 2>&1; then
  echo "[lidar] missing ros2 command" >&2
  exit 1
fi

if ! ros2 pkg prefix rslidar_sdk >/dev/null 2>&1; then
  echo "[lidar] rslidar_sdk is not visible; check driver/lidar/install/setup.bash" >&2
  exit 1
fi

echo "[lidar] launching rslidar_sdk ${RSLIDAR_LAUNCH}"
exec ros2 launch rslidar_sdk "${RSLIDAR_LAUNCH}"
