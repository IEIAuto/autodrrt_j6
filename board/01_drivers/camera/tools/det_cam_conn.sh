export LD_LIBRARY_PATH=./.jq/

#检查是否拷贝了配置文件至cfg目录
function check_cfg_copy {  
  # 定义配置文件目录和文件名  
  CFG_DIR="../cfg"  
  FILES=("vpm_config.json" "hb_j6dev.json")  
  
  # 遍历文件名数组  
  for FILE in "${FILES[@]}"; do  
      # 检查文件是否存在  
      if [ ! -f "$CFG_DIR/$FILE" ]; then   
          echo "请先从case_tztek拷贝配置文件至cfg目录下！！！"    
      fi  
  done  
}

function camera_func
{
    ./cam_reset.sh
    echo
}

change_rate(){
  bus=$1
  deserial_add=$2
  rate=$3
    #切速率
    i2ctransfer -f -y $bus w3@$deserial_add 0x00 0x10 $rate
    sleep 0.2
    i2ctransfer -f -y $bus w3@$deserial_add 0x00 0x11 $rate
    sleep 0.2
    #oneshot
    i2ctransfer -f -y $bus w3@$deserial_add 0x00 0x18 0x0f
    sleep 0.2
}

#切换速率为3G后再次检测
detect_camera_3G_rate(){
    bus=$1
    deserial_add=$2
    CONN_id=$3
    CONN_port_id=$4
    link_enable=$5
    
    #速率切换为3G
    change_rate "$bus" "$deserial_add" "0x11"
    
    output_3G_rate=$(i2cdetect -y -r $bus)
    if echo "$output_3G_rate" | grep -q '40 ' || echo "$output_3G_rate" | grep -q '42' ; then  
      echo "CONN_${CONN_id}_${CONN_port_id}相机连接正常"
    else
      echo "CONN_${CONN_id}_${CONN_port_id}相机连接异常，请检查"  
    fi
}

#检测相机设备连接函数
detect_camera() {  
    # 第一个参数：总线编号  
    bus=$1  
    # 第二个参数：设备地址  
    deserial_add=$2  
    # 第三个参数：要写入的数据  
    link_enable=$3 
    #第四个参数： port_id
    port_id=$4 
    #第五个参数: CONN_id
    CONN_id=$5
    #第六个参数：CONN_port_id
    CONN_port_id=$6
    
    #速率切换为6G
    change_rate "$bus" "$deserial_add" "0x22"
    
    # 执行第一个命令，切link  
    i2ctransfer -f -y $bus w3@$deserial_add 0x00 0x06 $link_enable
    #i2ctransfer写入的太快会导致写入失败，这里暂停0.2秒
    sleep 0.2
    # 执行第二个命令，并捕获其输出  
    output_6G_rate=$(i2cdetect -y -r $bus)  
    # 检查输出中是否包含0x40或0x42  
    if echo "$output_6G_rate" | grep -q '40 ' || echo "$output_6G_rate" | grep -q '42' ; then  
       echo "CONN_${CONN_id}_${CONN_port_id}相机连接正常" 
    else
       detect_camera_3G_rate "$i2c_bus" "$deserial_addr" "$CONN_id" "$CONN_port_id" 
    fi 
}

function read_cfg_parm
{ 
# 映射deserial_addr到i2c_bus  
declare -A i2c_bus_map  
i2c_bus_map[0x2d]=0  
i2c_bus_map[0x2e]=2  
i2c_bus_map[0x4e]=3    
  
# 映射deserial_port到link（十六进制字符串）  
link_map=("0xf1" "0xf2" "0xf4" "0xf8") 
while IFS= read -r line; do
        awk -F'[,: ]+' '{
            split($1, id, "pipeline"); # 分割出ID
            print id[2], $2, (NF >= 4 ? $4 : $3)
        }' <<< "$line" | while read pipeline_id rx_index vc_index; do
            #从hb_j6dev.ison获取deserial_index,deserial_port,deserial_addr
            deserial_index=$(./.jq/jq -r ".port_$pipeline_id.deserial_index" ../cfg/hb_j6dev.json)
            #echo "deserial_index:$deserial_index"
            deserial_port=$(./.jq/jq -r ".port_$pipeline_id.deserial_port" ../cfg/hb_j6dev.json)
            #echo "deserial_port:$deserial_port"
            deserial_addr=$(./.jq/jq -r ".deserial_$deserial_index.deserial_addr" ../cfg/hb_j6dev.json)
            #echo "deserial_addr:$deserial_addr"
            
            # 根据deserial_addr确定i2c_bus  
    if [[ -v i2c_bus_map[$deserial_addr] ]]; then  
        i2c_bus=${i2c_bus_map[$deserial_addr]}  
        #echo "i2c_bus:$i2c_bus"
    else  
        echo "Warning: No I2C bus mapping found for Deserial Addr: $deserial_addr, Key: $port_key"  
        i2c_bus="unknown"  
    fi  
    # 根据deserial_port确定link（注意：这里假设deserial_port是有效的索引）  
    if [[ $deserial_port -ge 0 && $deserial_port -lt ${#link_map[@]} ]]; then  
        link=${link_map[$deserial_port]} 
    else  
        echo "Warning: Invalid Deserial Port ($deserial_port) for Key: $port_key"  
        link="unknown"  
    fi 
    
    #根据i2c_bus来映射CONN_id
    case $i2c_bus in  
    0)  
        CONN_id=2  
        ;;  
    2)  
        CONN_id=3  
        ;;  
    3)  
        CONN_id=4  
        ;;  
    *)  
        echo "Invalid i2c_bus value: $i2c_bus"  
        exit 1  
        ;;  
    esac
    
    #根据deserial_port来映射CONN_port_id
    case $deserial_port in  
    0)  
        CONN_port_id=3  
        ;;  
    1)  
        CONN_port_id=4  
        ;;  
    2)  
        CONN_port_id=1  
        ;;  
    3)  
        CONN_port_id=2  
        ;;  
    *)  
        echo "Invalid deserial_port value: $deserial_port"  
        exit 1  
        ;;
    esac
     detect_camera "$i2c_bus" "$deserial_addr" "$link" "$pipeline_id" "$CONN_id" "$CONN_port_id"
            done
     done < <(./.jq/jq -r '
          to_entries[] |
          "\(.key): \(.value.vin_node0.cim.input.mipi.rx_index), \(.value.vin_node0.cim.input.mipi.vc_index)"
      ' "../cfg/vpm_config.json")
}

camera_func
check_cfg_copy
read_cfg_parm

echo "若相机连接异常, 请对照cfg目录下board_b24cf85.png检查"
