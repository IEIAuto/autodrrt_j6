#!/bin/bash

set -euo pipefail

# shellcheck disable=SC1091
source "$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)/common/system_env.sh"
load_system_profile

LOG_FILE="${LOG_FILE:-/var/log/top.log}"
TEMP_WARNING_C="${TEMP_WARNING_C:-80}"
TOP_CPU_THRESHOLD="${TOP_CPU_THRESHOLD:-10.0}"
TOP_MEM_THRESHOLD="${TOP_MEM_THRESHOLD:-10.0}"
RESOURCE_MONITOR_INTERVAL="${RESOURCE_MONITOR_INTERVAL:-10}"

mkdir -p "$(dirname "${LOG_FILE}")"
touch "${LOG_FILE}"
chmod 644 "${LOG_FILE}" 2>/dev/null || true

echo "[monitor] writing system resource log to ${LOG_FILE}"

write_sample() {
  {
    echo "================== $(date '+%Y-%m-%d %H:%M:%S') =================="

    for temp_file in /sys/class/thermal/thermal_zone*/temp; do
      [ -e "${temp_file}" ] || continue
      temp_raw="$(cat "${temp_file}" 2>/dev/null || true)"
      if [[ "${temp_raw}" =~ ^[0-9]+$ ]]; then
        temp_c=$((temp_raw / 1000))
        if [ "${temp_c}" -ge "${TEMP_WARNING_C}" ]; then
          zone_dir="$(dirname "${temp_file}")"
          zone_name="$(basename "${zone_dir}")"
          zone_type="$(cat "${zone_dir}/type" 2>/dev/null || echo unknown)"
          echo "[WARNING] High Temperature! ${zone_type} (${zone_name}): ${temp_c}C"
        fi
      fi
    done

    echo "[disk]"
    df -h / /userdata /userdata/nvme 2>/dev/null || df -h

    echo "[top]"
    top -b -n 1 | awk -v cpu="${TOP_CPU_THRESHOLD}" -v mem="${TOP_MEM_THRESHOLD}" '
      NR<=7 { print $0 }
      NR>7 {
        if ($9 >= cpu || $10 >= mem) {
          print $0
        }
      }
    '

    echo ""
  } >> "${LOG_FILE}"
}

while true; do
  write_sample
  if [ "${RESOURCE_MONITOR_ONCE:-false}" = "true" ]; then
    break
  fi
  sleep "${RESOURCE_MONITOR_INTERVAL}"
done
