#!/bin/bash

set -euo pipefail

install_python() {
  local runtime_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
  local python_root="${runtime_dir}/python"
  local python_target="${python_root}/bin/python3"
  local python_bundle="${runtime_dir}/deps/Python-3.10.12"
  local python_source
  local backup_root

  if [ ! -d "${python_bundle}" ]; then
    echo "[python] runtime bundle missing: ${python_bundle}" >&2
    return 1
  fi

  # The extracted bundle normally keeps the archive's install/ directory.
  # Also accept a bundle whose bin/ and lib/ are directly under Python-3.10.12.
  if [ -x "${python_bundle}/install/bin/python3" ]; then
    python_source="${python_bundle}/install"
  elif [ -x "${python_bundle}/bin/python3" ]; then
    python_source="${python_bundle}"
  else
    echo "[python] runtime bundle does not contain bin/python3: ${python_bundle}" >&2
    return 1
  fi

  if [ -L "${python_root}" ] && \
     [ "$(readlink -f "${python_root}")" = "$(readlink -f "${python_source}")" ] && \
     [ -x "${python_target}" ]; then
    echo "[python] project-local runtime link already installed: ${python_target}"
    return 0
  fi

  if [ -e "${python_root}" ] || [ -L "${python_root}" ]; then
    if [ ! -d "${python_root}" ] || [ -L "${python_root}" ]; then
      echo "[python] cannot replace unexpected runtime path: ${python_root}" >&2
      return 1
    fi

    backup_root="$(mktemp -d "${runtime_dir}/.python-backup.XXXXXX")"
    rmdir "${backup_root}"
    echo "[python] migrating copied runtime to a link: ${python_root} -> ${python_source}"
    mv "${python_root}" "${backup_root}"
  fi

  ln -s "${python_source}" "${python_root}"
  if [ ! -x "${python_target}" ]; then
    echo "[python] failed to create project-local runtime link: ${python_target}" >&2
    rm -f "${python_root}"
    if [ -n "${backup_root:-}" ]; then
      mv "${backup_root}" "${python_root}"
    fi
    return 1
  fi

  if [ -n "${backup_root:-}" ]; then
    rm -rf "${backup_root}"
  fi
  echo "[python] installed project-local runtime link: ${python_target} -> ${python_source}"
}

install_python
