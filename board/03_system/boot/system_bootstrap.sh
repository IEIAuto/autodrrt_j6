#!/bin/bash

set -euo pipefail

# shellcheck disable=SC1091
source "$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)/common/system_env.sh"
load_system_profile

if [ "${RUN_SYSTEM_INIT}" = "true" ]; then
  echo "[boot] running platform init"
  bash "${PROJECT_ROOT}/system/boot/init_once.sh"
fi

if [ "${RUN_ENV_CHECK}" = "true" ]; then
  echo "[boot] checking runtime environment"
  bash "${PROJECT_ROOT}/system/runtime/check_environment.sh"
fi

if [ "${AUTO_START_MONITOR}" = "true" ]; then
  echo "[boot] starting resource monitor"
  bash "${PROJECT_ROOT}/system/monitor/resource_monitor.sh" &
fi

if [ "${AUTO_START_TIME_SYNC}" = "true" ]; then
  echo "[boot] starting time sync"
  bash "${PROJECT_ROOT}/system/time_sync/gps_pps_ptp_sync.sh"
fi

echo "[boot] bootstrap finished"
