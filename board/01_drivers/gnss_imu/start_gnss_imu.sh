#!/bin/bash

set -euo pipefail

PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"

if [ -n "${GNSS_IMU_START_CMD:-}" ]; then
  echo "[gnss_imu] running custom command"
  exec bash -lc "${GNSS_IMU_START_CMD}"
fi

echo "[gnss_imu] no GNSS/IMU driver start command is configured" >&2
echo "[gnss_imu] set GNSS_IMU_START_CMD or add the driver under driver/gnss_imu" >&2
echo "[gnss_imu] project root: ${PROJECT_ROOT}" >&2
exit 1
