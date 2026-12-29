#!/bin/bash

IFACE="eth1"
CFG="/usr/hobot/lib/pkgconfig/automotive-slave.cfg"

echo "===== J6 gPTP Slave 启动 ====="
echo "网卡: $IFACE"
echo "配置: $CFG"

# 启动 ptp4l：J6 eth1 作为 gPTP Slave，同步网卡 PHC
ptp4l -i "$IFACE" -m -s -f "$CFG" &
PTP4L_PID=$!

sleep 2

# 将 eth0 的 PHC 时间同步到 J6 系统时间 CLOCK_REALTIME
phc2sys -s "$IFACE" -c CLOCK_REALTIME -S 0.1 -O 0 -m &
PHC2SYS_PID=$!

echo "===== J6 gPTP Slave 已启动 ====="
echo "ptp4l PID   : $PTP4L_PID"
echo "phc2sys PID : $PHC2SYS_PID"

wait
