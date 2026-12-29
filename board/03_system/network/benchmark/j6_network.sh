#!/usr/bin/env bash
# J6 端 iperf3 服务脚本
# 默认测试网口：eth0
# 默认端口：5201
#
# 用法：
#   chmod +x j6_iperf_server.sh
#   ./j6_iperf_server.sh
#
# 可选环境变量：
#   J6_IFACE=eth0
#   IPERF_PORT=5201
#   IPERF_BIN=/app/sample/S83_Sample/S83E11_Tztek/cam_sample/test_sample/iperf3

set -u

J6_IFACE="${J6_IFACE:-eth0}"
IPERF_PORT="${IPERF_PORT:-5201}"
DEFAULT_IPERF_BIN="/app/sample/S83_Sample/S83E11_Tztek/cam_sample/test_sample/iperf3"
IPERF_BIN="${IPERF_BIN:-$DEFAULT_IPERF_BIN}"

timestamp="$(date '+%Y%m%d_%H%M%S')"
LOG_DIR="${LOG_DIR:-/tmp/j6_network_test}"
LOG_FILE="${LOG_DIR}/iperf3_server_${timestamp}.log"

mkdir -p "$LOG_DIR"

if [[ ! -x "$IPERF_BIN" ]]; then
    if command -v iperf3 >/dev/null 2>&1; then
        IPERF_BIN="$(command -v iperf3)"
    else
        echo "[ERROR] 未找到可执行的 iperf3。"
        echo "请确认以下文件存在并具有执行权限："
        echo "  $DEFAULT_IPERF_BIN"
        exit 1
    fi
fi

echo "============================================================"
echo "J6 网络吞吐率测试服务端"
echo "============================================================"
echo "[INFO] 网口       : $J6_IFACE"
echo "[INFO] iperf3     : $IPERF_BIN"
echo "[INFO] 监听端口   : $IPERF_PORT"
echo "[INFO] 日志文件   : $LOG_FILE"
echo

if command -v ip >/dev/null 2>&1; then
    echo "[INFO] $J6_IFACE 地址信息："
    ip -br addr show "$J6_IFACE" 2>/dev/null || true
    echo
fi

if command -v ethtool >/dev/null 2>&1; then
    echo "[INFO] $J6_IFACE 链路信息："
    ethtool "$J6_IFACE" 2>/dev/null |
        grep -E 'Speed:|Duplex:|Link detected:' || true
    echo
fi

echo "[INFO] 启动 iperf3 服务端。PC 端连接示例："
echo "  iperf3 -c 192.168.55.62 -t 300 -i 1"
echo
echo "[INFO] 按 Ctrl+C 停止服务。"
echo "============================================================"

"$IPERF_BIN" -s -p "$IPERF_PORT" -i 1 2>&1 | tee "$LOG_FILE"
exit "${PIPESTATUS[0]}"
