#!/bin/bash

IFACE="eth0"
CFG="/home/orin/gPTP.cfg"

echo "===== Orin gPTP Master 启动 ====="
echo "网卡: $IFACE"
echo "配置: $CFG"

# 启动 gPTP，Orin 作为 Master
sudo ptp4l -i $IFACE -f $CFG -m &

sleep 2

# 将 Orin 系统时间同步到 eth0 的 PTP 硬件时钟
sudo phc2sys -s CLOCK_REALTIME -c $IFACE -S 0.1 -O 0 -m &

echo "===== gPTP 服务已启动 ====="

wait
