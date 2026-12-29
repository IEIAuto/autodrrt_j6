#!/bin/bash

# Common helpers for the system layer. Source this file from system scripts.

SYSTEM_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
PROJECT_ROOT="$(cd "${SYSTEM_DIR}/.." && pwd)"
PROFILE_FILE="${AUTODRRT_SYSTEM_PROFILE:-${AUTODRRT_PROFILE:-${SYSTEM_DIR}/env/default.env}}"

load_system_profile() {
  if [ -f "${PROFILE_FILE}" ]; then
    # shellcheck disable=SC1090
    source "${PROFILE_FILE}"
  else
    echo "[system] profile not found: ${PROFILE_FILE}" >&2
    return 1
  fi
}
