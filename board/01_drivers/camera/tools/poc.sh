# 查看I2C0上POC(MAX20087)的Camera电压:
# 若查看不到poc 先执行 modprobe i2c-mux-pca954x

bus=7; i2cset -y -f $bus 0x28 0x01 0x9f; i2cget -y -f $bus 0x28 0x06 >/dev/null; echo "POC1 Camera = $((`i2cget -y -f $bus 0x28 0x06` * 70))mV"
bus=9; i2cset -y -f $bus 0x29 0x01 0x9f; i2cget -y -f $bus 0x29 0x06 >/dev/null; echo "POC2 Camera = $((`i2cget -y -f $bus 0x29 0x06` * 70))mV"
bus=11; i2cset -y -f $bus 0x28 0x01 0x9f; i2cget -y -f $bus 0x28 0x06 >/dev/null; echo "POC3 Camera = $((`i2cget -y -f $bus 0x28 0x06` * 70))mV"