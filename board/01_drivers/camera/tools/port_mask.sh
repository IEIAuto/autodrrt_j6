#!/bin/bash

# 函数：检查 JSON 文件并根据位掩码修改
modify_json() {
    local bit_mask=$1
    local json_file=$2
    local key_prefix=$3

    # 检查 JSON 文件是否存在
    if [ ! -f "$json_file" ]; then
        echo "错误: $json_file 文件不存在。"
        exit 1
    fi

    # 读取 JSON 文件内容
    local json_content=$(cat "$json_file")

    # 获取所有相关编号（包括已禁用的）
    local all_numbers=$(echo "$json_content" | ./tools/.jq/jq -r "to_entries[] | select(.key | startswith(\"$key_prefix\")) | .key | sub(\"$key_prefix\"; \"\") | sub(\"_disable\"; \"\") | tonumber" | sort -n | uniq)

    # 检查 bit_mask 涉及的编号是否都存在
    local bit_index=0
    while [ $((bit_mask >> bit_index)) -gt 0 ]; do
        if [ $((bit_mask & (1 << bit_index))) -ne 0 ]; then
            if ! echo "$all_numbers" | grep -q "^$bit_index$"; then
                echo "错误: 输入的 bit_mask 包含 $json_file 文件中不存在的 $key_prefix$bit_index"
                exit 1
            fi
        fi
        ((bit_index++))
    done

    # 保存所有相关数据到临时键，并删除原键
    for number in $all_numbers; do
        local temp_key="${key_prefix}_temp_$number"
        local key="${key_prefix}$number"
        local disable_key="${key_prefix}${number}_disable"
        json_content=$(echo "$json_content" | ./tools/.jq/jq --arg key "$key" --arg disable_key "$disable_key" --arg temp_key "$temp_key" '
            if has($key) then
                .[$temp_key] = .[$key] | del(.[$key])
            elif has($disable_key) then
                .[$temp_key] = .[$disable_key] | del(.[$disable_key])
            else
                .
            end
        ')
    done

    # 根据位掩码设置新的键名称
    for number in $all_numbers; do
        local bit_position=$((2**number))
        local temp_key="${key_prefix}_temp_$number"
        local key="${key_prefix}$number"
        local disable_key="${key_prefix}${number}_disable"
        if [ $((bit_mask & bit_position)) -ne 0 ]; then
            # 启用：使用正常键
            json_content=$(echo "$json_content" | ./tools/.jq/jq --arg key "$key" --arg temp_key "$temp_key" '
                if has($temp_key) then
                    .[$key] = .[$temp_key] | del(.[$temp_key])
                else
                    .
                end
            ')
        else
            # 禁用：使用禁用键
            json_content=$(echo "$json_content" | ./tools/.jq/jq --arg disable_key "$disable_key" --arg temp_key "$temp_key" '
                if has($temp_key) then
                    .[$disable_key] = .[$temp_key] | del(.[$temp_key])
                else
                    .
                end
            ')
        fi
    done

    # 将修改后的 JSON 内容写回文件
    echo "$json_content" > "$json_file"
    echo "$json_file 文件已更新。"
}

# 检查是否提供了位掩码参数
if [ $# -ne 1 ]; then
    echo "用法: $0 <bit_mask>"
    exit 1
fi

bit_mask=$1

# 处理 hb_j6dev.json 文件的 port 配置
modify_json "$bit_mask" "./cfg/hb_j6dev.json" "port_"

# 处理 vpm_config.json 文件的 pipeline 配置
modify_json "$bit_mask" "./cfg/vpm_config.json" "pipeline"
    