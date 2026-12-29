#!/bin/bash

set -euo pipefail

# shellcheck disable=SC1091
source "$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)/common/system_env.sh"
load_system_profile

status=0

check_file() {
  local path="$1"
  local label="$2"

  if [ -e "${path}" ]; then
    echo "[runtime] ok: ${label} -> ${path}"
  else
    echo "[runtime] missing: ${label} -> ${path}" >&2
    status=1
  fi
}

check_python_runtime() {
  local python_root="${PROJECT_ROOT}/system/runtime/python"
  local python_target="${python_root}/bin/python3"
  local python_bundle="${PROJECT_ROOT}/system/runtime/deps/Python-3.10.12"
  local runtime_deps_dir="${PROJECT_ROOT}/system/runtime/deps/deps"

  check_file "${python_bundle}" "Python 3.10 runtime bundle"
  check_file "${runtime_deps_dir}" "runtime dependency directory"
  check_file "${python_target}" "project-local Python 3.10"

  if [ -x "${python_target}" ]; then
    "${python_target}" --version || status=1
  fi
}

check_python_runtime

if [ -L /usr/bin/python3 ]; then
  echo "[runtime] /usr/bin/python3 -> $(readlink /usr/bin/python3)"
else
  echo "[runtime] warning: /usr/bin/python3 is not a symlink"
fi

exit "${status}"
