#!/bin/bash

set -euo pipefail

# shellcheck disable=SC1091
source "$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)/common/system_env.sh"
load_system_profile

GPS_DEVICE="${GPS_DEVICE:-/dev/ttyS2}"
GPS_BAUD="${GPS_BAUD:-115200}"
PPS_DEVICE="${PPS_DEVICE:-/dev/pps1}"
PPS_NAME="$(basename "${PPS_DEVICE}")"
PPS_ASSERT_PATH="${PPS_ASSERT_PATH:-/sys/class/pps/${PPS_NAME}/assert}"
PTP_INTERFACE="${PTP_INTERFACE:-eth1}"
PTP_CONFIG="${PTP_CONFIG:-/userdata/R_M1-master.cfg}"
CHRONY_CONF="${CHRONY_CONF:-/etc/chrony.conf}"
START_PTP="${START_PTP:-true}"
GPSD_PATH="${GPSD_PATH:-/app/sample/S83_Sample/S83E10_Timesync/timesync_sample/third_party/bin/gpsd}"
CHRONYD_PATH="${CHRONYD_PATH:-/app/sample/S83_Sample/S83E10_Timesync/timesync_sample/third_party/bin/chronyd}"
CHRONYC_PATH="${CHRONYC_PATH:-/app/sample/S83_Sample/S83E10_Timesync/timesync_sample/third_party/bin/chronyc}"
VENDOR_LIB_DIR="${VENDOR_LIB_DIR:-/app/sample/S83_Sample/S83E10_Timesync/timesync_sample/third_party/lib}"

echo "========== J6 GPS + PPS time sync start =========="

if [ ! -e "${GPS_DEVICE}" ]; then
  echo "[time_sync] missing GPS device: ${GPS_DEVICE}" >&2
  exit 1
fi

echo "[time_sync] configuring GPS serial ${GPS_DEVICE}"
stty -F "${GPS_DEVICE}" speed "${GPS_BAUD}" cs8 -cstopb -parenb -parodd

echo "[time_sync] checking GPS output for 3 seconds"
timeout 3 cat "${GPS_DEVICE}" || true

echo "[time_sync] checking PPS signal"
if [ -e "${PPS_ASSERT_PATH}" ]; then
  for _ in 1 2 3; do
    cat "${PPS_ASSERT_PATH}" || true
    sleep 1
  done
else
  echo "[time_sync] warning: missing PPS assert path ${PPS_ASSERT_PATH}"
fi

echo "[time_sync] stopping conflicting time services"
systemctl stop systemd-timesyncd.service 2>/dev/null || true
systemctl stop gpsd.socket 2>/dev/null || true

echo "[time_sync] starting gpsd"
if [ -x "${GPSD_PATH}" ]; then
  "${GPSD_PATH}" -s "${GPS_BAUD}" -n "${GPS_DEVICE}" &
elif command -v gpsd >/dev/null 2>&1; then
  gpsd -n "${GPS_DEVICE}" &
else
  echo "[time_sync] missing gpsd" >&2
  exit 1
fi

sleep 2

echo "[time_sync] writing ${CHRONY_CONF}"
cat > "${CHRONY_CONF}" <<EOF
# PPS high precision source
refclock PPS ${PPS_DEVICE} refid PPS prefer precision 1e-7 poll 2

# GPS serial source from gpsd SHM
refclock SHM 0 refid GPSD precision 1e-1 delay 0.2 poll 2

makestep 10 -1
EOF

echo "[time_sync] starting chronyd"
if [ -x "${CHRONYD_PATH}" ]; then
  "${CHRONYD_PATH}" -f "${CHRONY_CONF}" -u root &
elif command -v chronyd >/dev/null 2>&1; then
  chronyd -f "${CHRONY_CONF}" &
else
  echo "[time_sync] missing chronyd" >&2
  exit 1
fi

sleep 3

if [ -d "${VENDOR_LIB_DIR}" ]; then
  export LD_LIBRARY_PATH="${VENDOR_LIB_DIR}:${LD_LIBRARY_PATH:-}"
fi

echo "[time_sync] checking chrony sources"
if [ -x "${CHRONYC_PATH}" ]; then
  "${CHRONYC_PATH}" sources -v || true
  sleep 10
  "${CHRONYC_PATH}" sources -v || true
elif command -v chronyc >/dev/null 2>&1; then
  chronyc sources -v || true
  sleep 10
  chronyc sources -v || true
else
  echo "[time_sync] warning: missing chronyc"
fi

echo "[time_sync] current system time"
date

if [ "${START_PTP}" = "true" ]; then
  echo "[time_sync] starting phc2sys on ${PTP_INTERFACE}"
  phc2sys -s CLOCK_REALTIME -c "${PTP_INTERFACE}" -S 0.1 -O 0 -m &

  sleep 2

  echo "[time_sync] starting ptp4l on ${PTP_INTERFACE}"
  if [ -f "${PTP_CONFIG}" ]; then
    ptp4l -i "${PTP_INTERFACE}" -f "${PTP_CONFIG}" -m &
  else
    echo "[time_sync] warning: missing PTP config ${PTP_CONFIG}; starting ptp4l without -f"
    ptp4l -i "${PTP_INTERFACE}" -m &
  fi

  sleep 2
fi

hwclock -u 2>/dev/null || true

if [ -e /sys/devices/platform/soc/soc:globaltime/globaltime ]; then
  echo 2 > /sys/devices/platform/soc/soc:globaltime/globaltime
fi

echo "========== J6 GPS + PPS time sync done =========="
