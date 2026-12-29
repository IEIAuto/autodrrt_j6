#!/bin/bash
# 相机触发到SOC数据到达延迟测量脚本
# 使用方法: ./measure_cam_latency.sh [pipeline_id] [timeout_ms]
# 例如: ./measure_cam_latency.sh 4 1000

set -e

# 加载配置文件获取GPIO和I2C映射
# 支持从任意目录运行，自动定位脚本所在路径
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
CFG_DIR="${SCRIPT_DIR}/../cfg"
VPM_CONFIG="${CFG_DIR}/vpm_config.json"
HB_CONFIG="${CFG_DIR}/hb_j6dev.json"
JQ_TOOL="${SCRIPT_DIR}/.jq/jq"

# 设置jq依赖库的搜索路径
export LD_LIBRARY_PATH="${SCRIPT_DIR}/.jq/:${LD_LIBRARY_PATH}"

# 默认参数
PIPELINE_ID=${1:-4}
TIMEOUT_MS=${2:-1000}

# I2C总线映射 (从det_cam_conn.sh)
declare -A i2c_bus_map
i2c_bus_map[0x2d]=0
i2c_bus_map[0x2e]=2
i2c_bus_map[0x4e]=3

# GPIO映射 (从cam_reset.sh)
declare -A gpio_cam_map
gpio_cam_map[0]=480  # gpio_cam_rx0
gpio_cam_map[1]=481  # gpio_cam_rx1
gpio_cam_map[2]=439  # gpio_cam_rx4

# Pipeline到GPIO和I2C参数的映射关系
declare -A pipeline_gpio_map
declare -A pipeline_i2c_bus_map
declare -A pipeline_deserial_addr_map

# 从配置文件读取pipeline对应的参数
function read_pipeline_config {
    local pid=$1

    # 获取deserial_index (port_X 在 hb_j6dev.json 中)
    local deserial_index
    deserial_index=$(${JQ_TOOL} -r ".port_${pid}.deserial_index" "${HB_CONFIG}" 2>/dev/null)

    # 获取deserial_addr
    local deserial_addr
    deserial_addr=$(${JQ_TOOL} -r ".deserial_${deserial_index}.deserial_addr" "${HB_CONFIG}" 2>/dev/null)

    # 获取i2c_bus
    local i2c_bus
    i2c_bus=${i2c_bus_map[$deserial_addr]}

    echo "$i2c_bus $deserial_addr"
}

# 导出GPIO
function enable_gpio {
    local gpio_num=$1

    if [ ! -d "/sys/class/gpio/gpio${gpio_num}" ]; then
        echo "$gpio_num" > /sys/class/gpio/export 2>/dev/null || true
        sleep 0.05
    fi

    echo out > /sys/class/gpio/gpio${gpio_num}/direction 2>/dev/null || true
    echo 0 > /sys/class/gpio/gpio${gpio_num}/value 2>/dev/null || true
}

# GPIO触发相机
function trigger_camera {
    local gpio_num=$1

    # 拉低 -> 等待 -> 拉高 (产生上升沿触发)
    echo 0 > /sys/class/gpio/gpio${gpio_num}/value
    sleep 0.01
    echo 1 > /sys/class/gpio/gpio${gpio_num}/value
}

# 等待Serializer响应 (检测0x40或0x42地址)
function wait_for_serializer {
    local bus=$1
    local timeout_ms=$2
    local start_time end_time latency_us

    start_time=$(date +%s%N)  # 纳秒

    local elapsed=0
    local interval_ms=1

    while [ $elapsed -lt $((timeout_ms * 1000000)) ]; do
        # 尝试读取Serializer地址0x40
        if i2cdetect -y -r $bus 2>/dev/null | grep -q '40 '; then
            end_time=$(date +%s%N)
            latency_us=$(( (end_time - start_time) / 1000 ))
            echo "SER_40_OK $latency_us"
            return 0
        fi

        # 尝试读取Serializer地址0x42
        if i2cdetect -y -r $bus 2>/dev/null | grep -q '42'; then
            end_time=$(date +%s%N)
            latency_us=$(( (end_time - start_time) / 1000 ))
            echo "SER_42_OK $latency_us"
            return 0
        fi

        sleep 0.001  # 1ms轮询
        elapsed=$(( ( $(date +%s%N) - start_time ) ))
    done

    echo "SER_TIMEOUT"
    return 1
}

# 测量单路相机延迟
function measure_single_camera {
    local pipeline_id=$1
    local timeout_ms=$2
    echo "=========================================="
    echo "测量 Pipeline ${pipeline_id} 触发延迟"
    echo "=========================================="
    local config=$(read_pipeline_config $pipeline_id)
    local i2c_bus=$(echo $config | awk '{print $1}')
    local deserial_addr=$(echo $config | awk '{print $2}')
    if [ -z "$i2c_bus" ] || [ "$i2c_bus" = "null" ]; then
        echo "错误: 无法获取Pipeline ${pipeline_id}的I2C配置"
        return 1
    fi
    echo "I2C Bus: ${i2c_bus}, Deserializer Addr: ${deserial_addr}"
    local gpio_num
    case $pipeline_id in
        3|4|5) gpio_num=480 ;;
        6|7|8|9) gpio_num=439 ;;
        *) gpio_num=480 ;;
    esac
    echo "GPIO: ${gpio_num}, Timeout: ${timeout_ms}ms"
    enable_gpio $gpio_num
    echo ""
    echo "[阶段1] 预热: GPIO触发唤醒Sensor..."
    trigger_camera $gpio_num
    local warm_result=$(wait_for_serializer $i2c_bus $timeout_ms)
    local warm_us=$(echo $warm_result | awk '{print $2}')
    echo "  唤醒延迟: ${warm_us} us (${warm_us} us = $((warm_us/1000)) ms)"

    echo ""
    echo "[阶段2] 稳态: 测量GPIO→SOC数据延迟..."
    # 记录触发前VIN/CIM中断计数
    local cim_base
    cim_base=$(cat /proc/interrupts 2>/dev/null | grep -E 'cim|mipi|vin' | head -5)
    echo "  触发前中断状态:"
    echo "$cim_base" | sed 's/^/    /'

    # 触发并测量
    local trigger_ts=$(date +%s%N)
    trigger_camera $gpio_num

    # 等待中断计数变化
    local cim_after timeout_left
    timeout_left=$timeout_ms
    local elapsed=0
    while [ $elapsed -lt $((timeout_ms * 1000)) ]; do
        sleep 0.001
        cim_after=$(cat /proc/interrupts 2>/dev/null | grep -E 'cim|mipi|vin' | head -5)
        if [ "$cim_after" != "$cim_base" ]; then
            break
        fi
        elapsed=$(( $(date +%s%N) / 1000000 - trigger_ts / 1000000 ))
    done
    local end_ts=$(date +%s%N)
    local soc_latency_us=$(( (end_ts - trigger_ts) / 1000 ))

    echo "  触发后中断状态:"
    echo "$cim_after" | sed 's/^/    /'
    echo ""
    echo "=========================================="
    echo "测量结果汇总:"
    echo "  Pipeline:    ${pipeline_id}"
    echo "  GPIO:        ${gpio_num}"
    echo "  I2C Bus:     ${i2c_bus}"
    echo "  阶段1(冷启动): GPIO→Serializer响应 = ${warm_us} us"
    echo "  阶段2(稳态):   GPIO→SOC中断触发   = ${soc_latency_us} us"
    echo "=========================================="
    echo "${pipeline_id} warm=${warm_us}us soc=${soc_latency_us}us" >> /tmp/cam_latency_result.txt
}

# 测量所有已配置的相机
function measure_all_cameras {
    echo ""
    echo "=========================================="
    echo "开始测量所有已配置的相机"
    echo "=========================================="

    # 清空结果文件
    > /tmp/cam_latency_result.txt

    # 从hb_j6dev.json获取所有已配置的port (port_X)
    local pipelines
    pipelines=$(${JQ_TOOL} -r 'to_entries | .[].key' "${HB_CONFIG}" 2>/dev/null | grep -E '^port_[0-9]+$' | sed 's/port_//')

    for pipeline in $pipelines; do
        measure_single_camera $pipeline $TIMEOUT_MS
        sleep 0.5  # 每次测量间隔
    done

    # 汇总结果
    echo ""
    echo "=========================================="
    echo "测量汇总"
    echo "=========================================="
    cat /tmp/cam_latency_result.txt
    echo "=========================================="
}

# 主流程
function main {
    echo ""
    echo "=========================================="
    echo "相机触发延迟测量工具"
    echo "=========================================="

    # 检查依赖
    if [ ! -f "${VPM_CONFIG}" ]; then
        echo "错误: 配置文件不存在 ${VPM_CONFIG}"
        exit 1
    fi

    if [ ! -f "${HB_CONFIG}" ]; then
        echo "错误: 配置文件不存在 ${HB_CONFIG}"
        exit 1
    fi

    if [ ! -x "${JQ_TOOL}" ]; then
        echo "错误: jq工具不存在或无执行权限: ${JQ_TOOL}"
        echo "请检查: ls -la ${SCRIPT_DIR}/.jq/"
        exit 1
    fi

    if [ -z "$1" ]; then
        # 无参数则测量所有相机
        measure_all_cameras
    else
        # 指定pipeline测量
        measure_single_camera $PIPELINE_ID $TIMEOUT_MS
    fi
}

main "$@"
