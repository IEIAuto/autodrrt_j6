#!/bin/bash

set -euo pipefail

# shellcheck disable=SC1091
source "$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)/common/system_env.sh"
load_system_profile

NETWORK_INTERFACE="${NETWORK_INTERFACE:-eth1}"
NETWORK_MODE="${NETWORK_MODE:-dhcp}"
NETWORK_STATIC_CIDR="${NETWORK_STATIC_CIDR:-192.168.4.4/24}"
NETWORK_FORCE_RECONFIGURE="${NETWORK_FORCE_RECONFIGURE:-false}"
NETWORK_ALLOW_SSH_DISCONNECT="${NETWORK_ALLOW_SSH_DISCONNECT:-false}"

echo "[network] checking ${NETWORK_INTERFACE} (${NETWORK_MODE})"

if ! ip link show "${NETWORK_INTERFACE}" >/dev/null 2>&1; then
  echo "[network] missing interface: ${NETWORK_INTERFACE}" >&2
  exit 1
fi

case "${NETWORK_MODE}" in
  dhcp|static)
    ;;
  *)
    echo "[network] unsupported NETWORK_MODE=${NETWORK_MODE}" >&2
    exit 1
    ;;
esac

current_ipv4="$(ip -o -4 addr show dev "${NETWORK_INTERFACE}" scope global | awk '{print $4}')"
if [ -n "${current_ipv4}" ] && [ "${NETWORK_FORCE_RECONFIGURE}" != "true" ]; then
  echo "[network] existing IPv4 configuration found on ${NETWORK_INTERFACE}: ${current_ipv4}"
  echo "[network] leaving existing configuration unchanged; set NETWORK_FORCE_RECONFIGURE=true to replace it"
  exit 0
fi

if [ "${NETWORK_FORCE_RECONFIGURE}" = "true" ] && [ -n "${SSH_CONNECTION:-}" ]; then
  ssh_client_ip="${SSH_CONNECTION%% *}"
  ssh_interface="$(ip route get "${ssh_client_ip}" 2>/dev/null | awk '{for (i = 1; i <= NF; i++) if ($i == "dev") {print $(i + 1); exit}}' || true)"

  if [ "${ssh_interface}" = "${NETWORK_INTERFACE}" ] && [ "${NETWORK_ALLOW_SSH_DISCONNECT}" != "true" ]; then
    echo "[network] refusing to reconfigure ${NETWORK_INTERFACE}: active SSH session uses this interface" >&2
    echo "[network] set NETWORK_ALLOW_SSH_DISCONNECT=true only when disconnecting SSH is acceptable" >&2
    exit 1
  fi
fi

ip link set "${NETWORK_INTERFACE}" up

if [ "${NETWORK_FORCE_RECONFIGURE}" = "true" ]; then
  echo "[network] replacing existing IPv4 configuration on ${NETWORK_INTERFACE}"
  ip addr flush dev "${NETWORK_INTERFACE}"
fi

case "${NETWORK_MODE}" in
  dhcp)
    carrier_file="/sys/class/net/${NETWORK_INTERFACE}/carrier"
    carrier_state="$(cat "${carrier_file}" 2>/dev/null || true)"
    if [ "${carrier_state}" != "1" ]; then
      echo "[network] no network cable detected on ${NETWORK_INTERFACE}; skipping DHCP"
      exit 0
    fi

    if ! command -v dhclient >/dev/null 2>&1; then
      echo "[network] missing command: dhclient" >&2
      exit 1
    fi

    if [ "${NETWORK_FORCE_RECONFIGURE}" = "true" ]; then
      dhclient -4 -r "${NETWORK_INTERFACE}" >/dev/null 2>&1 || true
    fi
    dhclient -4 "${NETWORK_INTERFACE}"
    ;;
  static)
    ip addr add "${NETWORK_STATIC_CIDR}" dev "${NETWORK_INTERFACE}"
    ;;
esac

ip -4 addr show dev "${NETWORK_INTERFACE}"
