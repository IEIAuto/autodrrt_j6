#!/bin/bash

set -euo pipefail

# shellcheck disable=SC1091
source "$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)/common/system_env.sh"
load_system_profile

LOG_FILE="${LOG_FILE:-/var/log/top.log}"
MODULE_NAME="i2c_mux_pca954x"
NVME_DEVICE="${NVME_DEVICE:-/dev/nvme0n1p1}"
NVME_MOUNT_POINT="${NVME_MOUNT_POINT:-/userdata/nvme}"

mkdir -p "$(dirname "${LOG_FILE}")"
touch "${LOG_FILE}"
chmod 644 "${LOG_FILE}" 2>/dev/null || true

log() {
  echo "$*" | tee -a "${LOG_FILE}"
}

export_gpio() {
  local pin="$1"
  if [ ! -d "/sys/class/gpio/gpio${pin}" ]; then
    echo "${pin}" > /sys/class/gpio/export 2>/dev/null || true
  fi
}

set_gpio_out() {
  local pin="$1"
  local value="$2"

  export_gpio "${pin}"
  echo out > "/sys/class/gpio/gpio${pin}/direction" 2>/dev/null || true
  echo "${value}" > "/sys/class/gpio/gpio${pin}/value" 2>/dev/null || true
}

pulse_gpio() {
  local pin="$1"

  export_gpio "${pin}"
  echo out > "/sys/class/gpio/gpio${pin}/direction" 2>/dev/null || true
  echo 0 > "/sys/class/gpio/gpio${pin}/value" 2>/dev/null || true
  sleep 0.1
  echo 1 > "/sys/class/gpio/gpio${pin}/value" 2>/dev/null || true
  sleep 0.1
}

ensure_symlink() {
  local link_path="$1"
  local target_path="$2"
  local label="$3"

  if [ ! -e "${target_path}" ]; then
    log "[init] skip ${label}: missing target ${target_path}"
    return 0
  fi

  if [ -L "${link_path}" ]; then
    if [ "$(readlink "${link_path}")" = "${target_path}" ]; then
      log "[init] ${label} link ok: ${link_path} -> ${target_path}"
      return 0
    fi

    log "[init] updating ${label} link: ${link_path} -> ${target_path}"
    rm -f "${link_path}"
    ln -s "${target_path}" "${link_path}"
    return 0
  fi

  if [ -e "${link_path}" ]; then
    local backup="${link_path}_backup_$(date +%Y%m%d%H%M%S)"
    log "[init] backing up existing ${label}: ${link_path} -> ${backup}"
    mv "${link_path}" "${backup}"
  fi

  log "[init] creating ${label} link: ${link_path} -> ${target_path}"
  ln -s "${target_path}" "${link_path}"
}

configure_python_runtime() {
  local python_root="${PROJECT_ROOT}/system/runtime/python"
  local python_target="${python_root}/bin/python3"
  local python_lib_target="${python_root}/lib/libpython3.10.so.1.0"

  if [ ! -x "${python_target}" ]; then
    log "[init] installing project-local Python runtime"
    bash "${PROJECT_ROOT}/system/runtime/install_python.sh"
  fi

  log "[init] normalizing project-local Python runtime links"
  ensure_symlink "/usr/bin/python" "${python_target}" "python"
  ensure_symlink "/usr/bin/python3" "${python_target}" "python3"
  ensure_symlink "/usr/lib/libpython3.10.so.1.0" "${python_lib_target}" "libpython3.10"
}

log "================== System Init Once: $(date '+%Y-%m-%d %H:%M:%S') =================="

log "[init] resetting camera GPIOs"
for pin in 480 477 481 479 439 443; do
  pulse_gpio "${pin}"
done

log "[init] loading camera I2C mux driver"
modprobe i2c-mux-pca954x 2>> "${LOG_FILE}" || log "[init] warning: failed to load i2c-mux-pca954x"
if lsmod | grep -q "^${MODULE_NAME}"; then
  log "[init] camera I2C mux driver loaded"
else
  log "[init] warning: camera I2C mux driver not visible in lsmod"
fi

if [ ! -d "${NVME_MOUNT_POINT}" ]; then
  mkdir -p "${NVME_MOUNT_POINT}"
  log "[init] created NVMe mount point: ${NVME_MOUNT_POINT}"
fi

if mountpoint -q "${NVME_MOUNT_POINT}"; then
  mounted_device="$(findmnt -n -o SOURCE --target "${NVME_MOUNT_POINT}" || true)"

  if [ "${mounted_device}" = "${NVME_DEVICE}" ]; then
    # Do not touch NVMe GPIOs or reload PCIe/NVMe drivers while the disk is in use.
    # This script can itself be executed from the NVMe mount point.
    log "[init] NVMe already mounted: ${NVME_DEVICE} -> ${NVME_MOUNT_POINT}; skipping NVMe hardware initialization"
  else
    log "[init] warning: ${NVME_MOUNT_POINT} is mounted by ${mounted_device:-unknown}, expected ${NVME_DEVICE}; skipping NVMe hardware initialization"
  fi
else
  # Avoid resetting a device that may already be mounted at a non-default target.
  nvme_existing_targets="$(findmnt -rn -S "${NVME_DEVICE}" -o TARGET 2>/dev/null || true)"
  if [ -n "${nvme_existing_targets}" ]; then
    log "[init] warning: ${NVME_DEVICE} is already mounted at ${nvme_existing_targets}; skipping NVMe hardware initialization"
  else
    log "[init] preparing NVMe GPIOs and driver"
    for pin in 506 507 509; do
      set_gpio_out "${pin}" 1
    done

    modprobe hobot-pcie-rc 2>> "${LOG_FILE}" || log "[init] warning: hobot-pcie-rc module not loaded"
    modprobe nvme 2>> "${LOG_FILE}" || log "[init] warning: nvme module not loaded"

    if [ -b "${NVME_DEVICE}" ]; then
      if mount "${NVME_DEVICE}" "${NVME_MOUNT_POINT}" 2>> "${LOG_FILE}"; then
        log "[init] mounted ${NVME_DEVICE} at ${NVME_MOUNT_POINT}"
      else
        log "[init] error: failed to mount ${NVME_DEVICE}"
      fi
    else
      log "[init] warning: missing NVMe block device ${NVME_DEVICE}"
    fi
  fi
fi

if [ "${AUTO_CONFIG_NETWORK:-true}" = "true" ]; then
  log "[init] configuring network"
  bash "${PROJECT_ROOT}/system/network/setup_network.sh" >> "${LOG_FILE}" 2>&1 || log "[init] warning: network setup failed"
fi

configure_python_runtime

log "[init] platform init finished"
