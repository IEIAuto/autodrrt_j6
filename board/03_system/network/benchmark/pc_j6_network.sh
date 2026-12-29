#!/usr/bin/env bash
# Ubuntu PC 端：J6 千兆以太网吞吐率、丢包率、时延自动测试
#
# 默认与截图中的测试条件一致：
#   吞吐率目标 J6 IP：192.168.55.62
#   iperf3 时长：300 秒
#   ping 目标：192.168.55.62
#   每个地址 ping 60 次，间隔 1 秒
#   判定条件：
#       TCP 接收平均速率 >= 900 Mbps
#       丢包率 = 0%
#       平均时延 < 5 ms
#
# 用法：
#   chmod +x pc_j6_network_test.sh
#   ./pc_j6_network_test.sh
#
# 可选环境变量示例：
#   IPERF_IP=192.168.55.61 IPERF_SECONDS=300 ./pc_j6_network_test.sh
#   PING_IPS="192.168.55.62" ./pc_j6_network_test.sh
#   RUN_REVERSE=1 ./pc_j6_network_test.sh
#   PC_IFACE=enp3s0 ./pc_j6_network_test.sh

set -u
set -o pipefail

IPERF_IP="${IPERF_IP:-192.168.55.62}"
IPERF_PORT="${IPERF_PORT:-5201}"
IPERF_SECONDS="${IPERF_SECONDS:-300}"
IPERF_INTERVAL="${IPERF_INTERVAL:-1}"
PING_IPS="${PING_IPS:-192.168.55.62}"
PING_COUNT="${PING_COUNT:-60}"
PING_INTERVAL="${PING_INTERVAL:-1}"
PING_TIMEOUT="${PING_TIMEOUT:-2}"
THROUGHPUT_LIMIT_MBPS="${THROUGHPUT_LIMIT_MBPS:-900}"
LATENCY_LIMIT_MS="${LATENCY_LIMIT_MS:-5}"
RUN_REVERSE="${RUN_REVERSE:-0}"
PC_IFACE="${PC_IFACE:-}"

timestamp="$(date '+%Y%m%d_%H%M%S')"
RESULT_DIR="${RESULT_DIR:-$PWD/j6_network_result_${timestamp}}"
SUMMARY_FILE="$RESULT_DIR/summary.csv"
REPORT_FILE="$RESULT_DIR/report.txt"

mkdir -p "$RESULT_DIR"

for cmd in iperf3 ping ip awk sed grep python3; do
    if ! command -v "$cmd" >/dev/null 2>&1; then
        echo "[ERROR] 缺少命令：$cmd"
        if [[ "$cmd" == "iperf3" ]]; then
            echo "Ubuntu 安装命令：sudo apt update && sudo apt install -y iperf3"
        fi
        exit 1
    fi
done

if [[ -z "$PC_IFACE" ]]; then
    PC_IFACE="$(ip route get "$IPERF_IP" 2>/dev/null |
        awk '{for (i=1; i<=NF; i++) if ($i=="dev") {print $(i+1); exit}}')"
fi

{
    echo "J6 网络测试报告"
    echo "测试时间：$(date '+%F %T %z')"
    echo "PC 网口：${PC_IFACE:-未识别}"
    echo "iperf3 目标：${IPERF_IP}:${IPERF_PORT}"
    echo "iperf3 时长：${IPERF_SECONDS} 秒"
    echo "ping 目标：${PING_IPS}"
    echo "ping 次数：${PING_COUNT}，间隔：${PING_INTERVAL} 秒"
    echo "吞吐率参考值：>= ${THROUGHPUT_LIMIT_MBPS} Mbps"
    echo "丢包率要求：0%"
    echo "平均时延要求：< ${LATENCY_LIMIT_MS} ms"
    echo
} | tee "$REPORT_FILE"

echo "test_type,target,direction,metric_1,metric_2,result,log_file" > "$SUMMARY_FILE"

echo "============================================================" | tee -a "$REPORT_FILE"
echo "1. PC 网络接口与路由信息" | tee -a "$REPORT_FILE"
echo "============================================================" | tee -a "$REPORT_FILE"

if [[ -n "$PC_IFACE" ]]; then
    ip -br addr show "$PC_IFACE" 2>&1 | tee "$RESULT_DIR/pc_interface.txt" | tee -a "$REPORT_FILE"
else
    echo "[WARN] 未自动识别 PC 出口网口，但不影响使用默认路由继续测试。" | tee -a "$REPORT_FILE"
fi

ip route get "$IPERF_IP" 2>&1 |
    tee "$RESULT_DIR/route_to_${IPERF_IP}.txt" |
    tee -a "$REPORT_FILE"

if [[ -n "$PC_IFACE" ]] && command -v ethtool >/dev/null 2>&1; then
    {
        echo
        echo "链路状态："
        ethtool "$PC_IFACE" 2>/dev/null |
            grep -E 'Speed:|Duplex:|Auto-negotiation:|Link detected:' || true
    } | tee "$RESULT_DIR/ethtool_${PC_IFACE}.txt" | tee -a "$REPORT_FILE"
fi

echo | tee -a "$REPORT_FILE"
echo "============================================================" | tee -a "$REPORT_FILE"
echo "2. ping 丢包率与时延测试" | tee -a "$REPORT_FILE"
echo "============================================================" | tee -a "$REPORT_FILE"

overall_fail=0

for target in $PING_IPS; do
    safe_target="${target//./_}"
    ping_log="$RESULT_DIR/ping_${safe_target}.log"

    echo | tee -a "$REPORT_FILE"
    echo "[PING] 测试 $target，共 $PING_COUNT 次，间隔 $PING_INTERVAL 秒" |
        tee -a "$REPORT_FILE"

    ping_cmd=(ping -c "$PING_COUNT" -i "$PING_INTERVAL" -W "$PING_TIMEOUT")
    if [[ -n "$PC_IFACE" ]]; then
        ping_cmd+=(-I "$PC_IFACE")
    fi
    ping_cmd+=("$target")

    "${ping_cmd[@]}" 2>&1 | tee "$ping_log"
    ping_rc=${PIPESTATUS[0]}

    loss_pct="$(sed -n 's/.* \([0-9.]\+\)% packet loss.*/\1/p' "$ping_log" | tail -n 1)"
    avg_ms="$(awk -F'=' '
        /^rtt |^round-trip / {
            gsub(/[[:space:]]/, "", $2);
            split($2, a, "/");
            print a[2]
        }' "$ping_log" | tail -n 1)"

    loss_pct="${loss_pct:-100}"
    avg_ms="${avg_ms:-N/A}"

    ping_result="FAIL"
    if [[ "$ping_rc" -eq 0 && "$loss_pct" == "0" && "$avg_ms" != "N/A" ]]; then
        if python3 - "$avg_ms" "$LATENCY_LIMIT_MS" <<'PY'
import sys
avg = float(sys.argv[1])
limit = float(sys.argv[2])
sys.exit(0 if avg < limit else 1)
PY
        then
            ping_result="PASS"
        fi
    fi

    if [[ "$ping_result" != "PASS" ]]; then
        overall_fail=1
    fi

    {
        echo "[PING] $target：丢包率=${loss_pct}%，平均时延=${avg_ms} ms，结果=${ping_result}"
    } | tee -a "$REPORT_FILE"

    echo "ping,$target,N/A,loss=${loss_pct}%,avg_rtt=${avg_ms}ms,$ping_result,$ping_log" \
        >> "$SUMMARY_FILE"
done

run_iperf_test() {
    local direction="$1"
    local reverse_arg=()
    local suffix="forward"

    if [[ "$direction" == "reverse" ]]; then
        reverse_arg=(-R)
        suffix="reverse"
    fi

    local json_log="$RESULT_DIR/iperf3_${suffix}.json"
    local text_summary="$RESULT_DIR/iperf3_${suffix}_summary.txt"
    local interval_csv="$RESULT_DIR/iperf3_${suffix}_intervals.csv"

    echo | tee -a "$REPORT_FILE"
    echo "============================================================" | tee -a "$REPORT_FILE"
    if [[ "$direction" == "forward" ]]; then
        echo "3. iperf3 吞吐率测试：PC -> J6" | tee -a "$REPORT_FILE"
    else
        echo "4. iperf3 反向吞吐率测试：J6 -> PC" | tee -a "$REPORT_FILE"
    fi
    echo "============================================================" | tee -a "$REPORT_FILE"

    echo "[IPERF3] 请确认 J6 端已运行：./iperf3 -s -i 1" |
        tee -a "$REPORT_FILE"

    iperf3 -c "$IPERF_IP" -p "$IPERF_PORT" \
        -t "$IPERF_SECONDS" -i "$IPERF_INTERVAL" \
        "${reverse_arg[@]}" -J > "$json_log" 2>&1
    local iperf_rc=$?

    python3 - "$json_log" "$text_summary" "$interval_csv" <<'PY'
import csv
import json
import sys
from pathlib import Path

json_path = Path(sys.argv[1])
summary_path = Path(sys.argv[2])
csv_path = Path(sys.argv[3])

try:
    data = json.loads(json_path.read_text(encoding="utf-8"))
except Exception as exc:
    summary_path.write_text(f"无法解析 iperf3 JSON：{exc}\n", encoding="utf-8")
    sys.exit(2)

error = data.get("error")
end = data.get("end", {})
sum_received = end.get("sum_received", {})
sum_sent = end.get("sum_sent", {})

recv_bps = float(sum_received.get("bits_per_second", 0) or 0)
sent_bps = float(sum_sent.get("bits_per_second", 0) or 0)
retransmits = sum_sent.get("retransmits", "N/A")
seconds = float(sum_received.get("seconds", sum_sent.get("seconds", 0)) or 0)

lines = []
if error:
    lines.append(f"iperf3 错误：{error}")
lines.extend([
    f"测试时长：{seconds:.3f} s",
    f"发送平均速率：{sent_bps / 1e6:.3f} Mbps",
    f"接收平均速率：{recv_bps / 1e6:.3f} Mbps",
    f"TCP 重传次数：{retransmits}",
])
summary_path.write_text("\n".join(lines) + "\n", encoding="utf-8")

with csv_path.open("w", newline="", encoding="utf-8") as f:
    writer = csv.writer(f)
    writer.writerow(["start_s", "end_s", "sender_mbps", "receiver_mbps", "retransmits"])
    for interval in data.get("intervals", []):
        streams = interval.get("streams", [])
        sender_bps_i = 0.0
        receiver_bps_i = 0.0
        retrans_i = 0
        start = None
        end_i = None
        for stream in streams:
            start = stream.get("start", start)
            end_i = stream.get("end", end_i)
            bps = float(stream.get("bits_per_second", 0) or 0)
            if stream.get("sender") is True:
                sender_bps_i += bps
                retrans_i += int(stream.get("retransmits", 0) or 0)
            elif stream.get("sender") is False:
                receiver_bps_i += bps
        writer.writerow([
            "" if start is None else f"{float(start):.3f}",
            "" if end_i is None else f"{float(end_i):.3f}",
            f"{sender_bps_i / 1e6:.3f}",
            f"{receiver_bps_i / 1e6:.3f}",
            retrans_i,
        ])

print(f"{recv_bps / 1e6:.6f}")
print(retransmits)
PY
    local parse_rc=$?

    cat "$text_summary" | tee -a "$REPORT_FILE"

    local recv_mbps="0"
    local retransmits="N/A"
    if [[ "$parse_rc" -eq 0 ]]; then
        recv_mbps="$(python3 - "$json_log" <<'PY'
import json, sys
data = json.load(open(sys.argv[1], encoding="utf-8"))
print(float(data.get("end", {}).get("sum_received", {}).get("bits_per_second", 0) or 0) / 1e6)
PY
)"
        retransmits="$(python3 - "$json_log" <<'PY'
import json, sys
data = json.load(open(sys.argv[1], encoding="utf-8"))
print(data.get("end", {}).get("sum_sent", {}).get("retransmits", "N/A"))
PY
)"
    fi

    local throughput_result="FAIL"
    if [[ "$iperf_rc" -eq 0 && "$parse_rc" -eq 0 ]]; then
        if python3 - "$recv_mbps" "$THROUGHPUT_LIMIT_MBPS" <<'PY'
import sys
value = float(sys.argv[1])
limit = float(sys.argv[2])
sys.exit(0 if value >= limit else 1)
PY
        then
            throughput_result="PASS"
        fi
    fi

    if [[ "$throughput_result" != "PASS" ]]; then
        overall_fail=1
    fi

    echo "[IPERF3] 接收平均速率=${recv_mbps} Mbps，重传=${retransmits}，结果=${throughput_result}" |
        tee -a "$REPORT_FILE"

    echo "iperf3,$IPERF_IP,$direction,throughput=${recv_mbps}Mbps,retransmits=${retransmits},$throughput_result,$json_log" \
        >> "$SUMMARY_FILE"
}

run_iperf_test "forward"

if [[ "$RUN_REVERSE" == "1" ]]; then
    run_iperf_test "reverse"
fi

echo | tee -a "$REPORT_FILE"
echo "============================================================" | tee -a "$REPORT_FILE"
echo "测试完成" | tee -a "$REPORT_FILE"
echo "============================================================" | tee -a "$REPORT_FILE"
echo "结果目录：$RESULT_DIR" | tee -a "$REPORT_FILE"
echo "汇总文件：$SUMMARY_FILE" | tee -a "$REPORT_FILE"
echo "文本报告：$REPORT_FILE" | tee -a "$REPORT_FILE"

if [[ "$overall_fail" -eq 0 ]]; then
    echo "总结果：PASS" | tee -a "$REPORT_FILE"
    exit 0
else
    echo "总结果：FAIL，请检查各项日志。" | tee -a "$REPORT_FILE"
    exit 2
fi
