#!/bin/bash

echo "========== J6 GPS + PPS 授时开始 =========="

# 1️⃣ 配置串口M22
echo "[1] 配置串口 ttyS2..."
# stty -F /dev/ttyS2 ispeed 115200 ospeed 115200 cs8
stty -F /dev/ttyS2 speed 115200 cs8 -cstopb -parenb -parodd  

# 2️⃣ 检查GPS GNRMC数据
echo "[2] 检查 GPS 串口输出（3秒）..."
timeout 3 cat /dev/ttyS2

# 3️⃣ 检查 PPS 数据
#echo "[4] 检查 PPS 信号..."
#cp /userdata/ppstest /usr/bin/
#chmod +x /usr/bin/ppstest
#if [ -e /dev/pps1 ]; then
#    ppstest /dev/pps1 &
#    sleep 2
#    pkill ppstest
#else
#    echo "⚠️ 未发现 /dev/pps1"
#fi
echo "[3] 检查 PPS 信号..."
if [ -e /sys/class/pps/pps1/assert ]; then
    echo "[PPS] 检测中..."
    for i in {1..3}; do
        cat /sys/class/pps/pps1/assert
        sleep 1
    done
else
    echo "⚠️ PPS 设备不存在"
fi

# 4️⃣ 停止系统已有授时服务
echo "[4] 停止系统已有授时服务..."
systemctl stop systemd-timesyncd.service 2>/dev/null
systemctl stop gpsd.socket 2>/dev/null


# 5️⃣ 启动 gpsd
echo "[5] 启动 gpsd..."
GPSD_PATH="/app/sample/S83_Sample/S83E10_Timesync/timesync_sample/third_party/bin/gpsd"
if [ -f "$GPSD_PATH" ]; then
    $GPSD_PATH -s 115200 -n /dev/ttyS2 &
else
    echo "⚠️ 未找到厂家gpsd，尝试系统gpsd"
    gpsd -n /dev/ttyS2 &
fi

sleep 2

# 6️⃣ 写 chrony.conf
echo "[6] 配置 chrony..."

cat > /etc/chrony.conf <<EOF
# PPS（高精度）
refclock PPS /dev/pps1 refid PPS prefer precision 1e-7 poll 2

# GPS（串口）
refclock SHM 0 refid GPSD precision 1e-1 delay 0.2 poll 2

makestep 10 -1
EOF

# 7️⃣ 启动 chronyd
echo "[7] 启动 chronyd..."
CHRONYD_PATH="/app/sample/S83_Sample/S83E10_Timesync/timesync_sample/third_party/bin/chronyd"

if [ -f "$CHRONYD_PATH" ]; then
    $CHRONYD_PATH -f /etc/chrony.conf -u root &
else
    chronyd -f /etc/chrony.conf &
fi

sleep 3

# 8️⃣ 查看授时状态
echo "[8] 查看 chrony 状态..."
CHRONYC_PATH="/app/sample/S83_Sample/S83E10_Timesync/timesync_sample/third_party/bin/chronyc"
cp /app/sample/S83_Sample/S83E10_Timesync/timesync_sample/third_party/lib/* /usr/lib

if [ -f "$CHRONYC_PATH" ]; then
    "$CHRONYC_PATH" sources -v

    sleep 10
    "$CHRONYC_PATH" sources -v
else
    echo "⚠️ chronyc 不存在或不可执行"
fi

# 9️⃣ 查看系统时间
echo "[9] 当前系统时间："
date

#  测试是否自动校时
echo "[10] 修改系统时间测试..."
date -s "2000-01-01 00:00:00"
sleep 15
echo "修改后时间："
date

echo "========== GPS给J6A核授时流程结束 =========="

echo "========== J6A核通过ptp同步R核RTC时间======="
#启动phc2sys
echo "[11] 启动 phc2sys 同步系统时钟到与网络接口的PTP硬件时钟PHC"
phc2sys -s CLOCK_REALTIME -c eth1 -S 0.1 -O 0 -m &
PHC2SYS_PID=$!

sleep 2

#启动ptp4l
echo "[12] 启动ptp4l 同步 PTP 网络时间"
ptp4l -i eth1 -f /userdata/R_M1-master.cfg -m &
PTP4L_PID=$!

sleep 2

hwclock -u

echo 2 >/sys/devices/platform/soc/soc:globaltime/globaltime

echo "========== GPS给J6A核 RTC 授时流程结束 =========="
