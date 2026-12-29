# RX0(其他RX对应路径mipi_host#)的实际运行配置查看:
host=0;
cat /sys/class/vps/mipi_host$host/status/cfg
# 查看RX0的错误计数,正常应该全为0:
cat /sys/class/vps/mipi_host$host/status/icnt
# 也可直接查看dmesg及中断信息: 查看mipi驱动的打印: 主要关注相关fatal的错误打印
dmesg |grep mipi
# 查看mipi中断计数:
cat /proc/interrupts |grep mipi


#若接入时CIM有报错，如下:
#[29243.678578] cim ipi0 height error
#[29243.710421] cim ipi0 width error
#此种情况，多为SENSOR实际输出的分辨率与CIM/CIMDMA的目标分辨率配置不同。此时应检查SENSOR输际输出分辨率配置，可通过CIM的寄存器dump功能确认

# 查看CIM0的分辨率配置(指定IPIx):
cat /sys/devices/platform/soc/37430000.cim/regdump && dmesg -c |grep DUMP |grep IMG |grep IPI

# CIM1分辨率配置(指定IPIx):
cat /sys/devices/platform/soc/37630000.cim/regdump && dmesg -c |grep DUMP |grep IMG |grep IPI

# CIM4分辨率配置(指定IPIx):
cat /sys/devices/platform/soc/37c30000.cim/regdump && dmesg -c |grep DUMP |grep IMG |grep IPI

# 有IPI的分辨率配置:
#[29707.171320] [DUMP] reg:[CIM_IPI0_IMG_SIZE][0x0010], value:[0x0F000870] --> IPI0: 0xF00->3840, 0x870->2160


#若无法直接确认SENSOR输出，可通过CIM的调试寄存器辅助确认
# CIM0的IPI接收状态(指定IPIx):
cat /sys/devices/platform/soc/37430000.cim/regdump && dmesg -c |grep DUMP |grep DBG |grep IPI

# CIM1的IPI接收状态(指定IPIx):
cat /sys/devices/platform/soc/37630000.cim/regdump && dmesg -c |grep DUMP |grep DBG |grep IPI

# CIM4的IPI接收状态(指定IPIx):
cat /sys/devices/platform/soc/37c30000.cim/regdump && dmesg -c |grep DUMP |grep DBG |grep IPI\n

# 有IPI的接收状态:
#[30538.433144] [DUMP] reg:[CIM_IPI0_DBG][0x0600], value:[0x0F0002D6] --> IPI0: 0xF00->3840, 0x2D6->726
#该DBG值为瞬时状态，不能精确的反馈实际接收分辨率，但可以作为参考:
#--多次读取可通过读到的最大宽高，确认SENSOR实际输出。
#--对于分辨率不符的配置，需修改SENSOR输出分辨率，或修改CIM的分辨率适配。