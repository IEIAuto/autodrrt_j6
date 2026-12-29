#!/bin/bash
export LD_LIBRARY_PATH=$LD_LIBRARY_PATH:./tools/.jq/:./demo/lib/
export LD_LIBRARY_PATH=${LD_LIBRARY_PATH}:/userdata/deps

#ROS_LINK="/opt/ros/humble"
#ROS_TARGET="/userdata/humble"
#if [ -L "$ROS_LINK" ]; then
#    # 检查现有链接是否正确
#    if [ "$(readlink "$ROS_LINK")" = "$ROS_TARGET" ]; then
#        echo "ROS软链接已正确存在：$ROS_LINK -> $ROS_TARGET"
#    else
#        echo "ROS软链接指向错误，更新中..."
#        rm -f "$ROS_LINK"  # 删除错误链接
#        ln -s "$ROS_TARGET" "$ROS_LINK"
#    fi
#elif [ -e "$ROS_LINK" ]; then
#    # 存在非链接文件/目录，先备份再创建链接
#    echo "$ROS_LINK已存在但不是软链接，备份后创建链接..."
#    mv "$ROS_LINK" "${ROS_LINK}_backup_$(date +%Y%m%d%H%M%S)"
#    ln -s "$ROS_TARGET" "$ROS_LINK"
#else
#    # 不存在则直接创建
#    echo "创建ROS软链接：$ROS_LINK -> $ROS_TARGET"
#    ln -s "$ROS_TARGET" "$ROS_LINK"
#fi
#
## 加载ROS环境（可重复执行）
#echo "加载ROS环境..."
#source /opt/ros/humble/setup.bash
#
#
## 处理Python软链接 -> usr/bin/python
#PYTHON_TARGET="/userdata/Python-3.10.12/install/bin/python3"
#PY_LINK1="/usr/bin/python"
#if [ -L "$PY_LINK1" ]; then
#    if [ "$(readlink "$PY_LINK1")" = "$PYTHON_TARGET" ]; then
#        echo "Python软链接已正确存在：$PY_LINK1 -> $PYTHON_TARGET"
#    else
#        echo "Python软链接$PY_LINK1指向错误，更新中..."
#        rm -f "$PY_LINK1"
#        ln -s "$PYTHON_TARGET" "$PY_LINK1"
#    fi
#elif [ -e "$PY_LINK1" ]; then
#    echo "$PY_LINK1已存在但不是软链接，备份后创建链接..."
#    mv "$PY_LINK1" "${PY_LINK1}_backup_$(date +%Y%m%d%H%M%S)"
#    ln -s "$PYTHON_TARGET" "$PY_LINK1"
#else
#    echo "创建Python软链接：$PY_LINK1 -> $PYTHON_TARGET"
#    ln -s "$PYTHON_TARGET" "$PY_LINK1"
#fi
#
## 处理/usr/bin/python3
#PY_LINK2="/usr/bin/python3"
#if [ -L "$PY_LINK2" ]; then
#    if [ "$(readlink "$PY_LINK2")" = "$PYTHON_TARGET" ]; then
#        echo "Python3软链接已正确存在：$PY_LINK2 -> $PYTHON_TARGET"
#    else
#        echo "Python3软链接$PY_LINK2指向错误，更新中..."
#        rm -f "$PY_LINK2"
#        ln -s "$PYTHON_TARGET" "$PY_LINK2"
#    fi
#elif [ -e "$PY_LINK2" ]; then
#    echo "$PY_LINK2已存在但不是软链接，备份后创建链接..."
#    mv "$PY_LINK2" "${PY_LINK2}_backup_$(date +%Y%m%d%H%M%S)"
#    ln -s "$PYTHON_TARGET" "$PY_LINK2"
#else
#    echo "创建Python3软链接：$PY_LINK2 -> $PYTHON_TARGET"
#    ln -s "$PYTHON_TARGET" "$PY_LINK2"
#fi
#
## 处理libpython3.10.so.1.0软链接
#LIB_TARGET="/userdata/Python-3.10.12/install/lib/libpython3.10.so.1.0"
#LIB_LINK="/usr/lib/libpython3.10.so.1.0"
#if [ -L "$LIB_LINK" ]; then
#    if [ "$(readlink "$LIB_LINK")" = "$LIB_TARGET" ]; then
#        echo "libpython软链接已正确存在：$LIB_LINK -> $LIB_TARGET"
#    else
#        echo "libpython软链接$LIB_LINK指向错误，更新中..."
#        rm -f "$LIB_LINK"
#        ln -s "$LIB_TARGET" "$LIB_LINK"
#    fi
#elif [ -e "$LIB_LINK" ]; then
#    echo "$LIB_LINK已存在但不是软链接，备份后创建链接..."
#    mv "$LIB_LINK" "${LIB_LINK}_backup_$(date +%Y%m%d%H%M%S)"
#    ln -s "$LIB_TARGET" "$LIB_LINK"
#else
#    echo "创建libpython软链接：$LIB_LINK -> $LIB_TARGET"
#    ln -s "$LIB_TARGET" "$LIB_LINK"
#fi


#定义一个数存放掩码
sum_of_squares=0
# 指定pipeline_id存储文件的路径  
pipeline_ids_file="pipeline_ids.txt"  
# 清空或创建pipeline_id存储文件  
> "$pipeline_ids_file"

#遍历读取相机的pipeline_id
function read_pipeline_id
{ 
while IFS= read -r line; do
        awk -F'[,: ]+' '{
            split($1, id, "pipeline"); # 分割出ID
            print id[2], $2, (NF >= 4 ? $4 : $3)
        }' <<< "$line" | while read pipeline_id rx_index vc_index; do
            echo "$pipeline_id" >> "$pipeline_ids_file"
            done
     done < <(./tools/.jq/jq -r '
          to_entries[] |
          "\(.key): \(.value.vin_node0.cim.input.mipi.rx_index), \(.value.vin_node0.cim.input.mipi.vc_index)"
      ' "cfg/vpm_config.json")
}

#计算掩码
function get_mask
{
    while IFS= read -r pipeline_id; do   
        ((sum_of_squares += 2 ** pipeline_id))
    done < "$pipeline_ids_file"  
    rm "$pipeline_ids_file"
}

# 打印帮助信息的函数  
show_help(){
    echo  -e "使用方法:
    格式: ./tztek_camera.sh \033[31m功能名称  \033[0m
    例如: ./tztek_camera.sh demo   
    含义: 获取相机数据\n"
    
    echo -e "\033[36m功能列表:
    功能1: demo 获取相机数据
    功能2: jpg  保存jpg数据
    功能3: rtsp 推流
    功能4: parm 获取相机内参\033[0m"
}

function camera_func
{
    ./demo/camera_demo_j6 $param2
    #./demo/ros2_nv12_demo
}

function ros2raw_func
{
   ./demo/ros2_nv12_demo
}
function rtsps_func
{
    echo " rtsp推流 "
    cp ./demo/lib/libvideoenc.so /usr/lib
    cp ./demo/lib/librtsps.so /usr/lib
    cp ./demo/lib/librtppay.so /usr/lib
    #cp -a ./demo/lib/libmultimedia.so* /usr/lib
    cp -a ./demo/lib/libhbmem.so* /usr/lib
    cp -a ./demo/lib/libgdcbin.so* /usr/lib
    ./demo/rtsps_demo $param2
}

function ros2_func_sub
{
    echo "ros2订阅,需安装ros2环境,目前订阅,的是jpeg数据"
    ./demo/ros2_demo_sub "$@"
}

function jpegenc_func
{
    echo "保存jpeg数据"
    cp ./demo/lib/libjpegenc.so /usr/lib
    cp  -a ./demo/lib/libmultimedia.so* /usr/lib
    cp  -a ./demo/lib/libhbmem.so* /usr/lib
    cp  -a ./demo/lib/libgdcbin.so* /usr/lib
    ./demo/jpegenc_demo $param2
}

function getparm_func
{
    echo "获取相机内参"
    ./demo/getparm_demo $param2
}

function ros2_yuv_func
{
    echo "ros2发布,需安装ros2环境,目前发布的是yuv数据"
    ./demo/ros2_demo_yuv $param2
}

function ros2_jpg_func
{
    echo "ros2发布,需安装ros2环境,目前发布的是jpeg数据"
    ./demo/ros2_demo_jpg $param2
}

function diag_test_func
{
    echo "诊断故障注入测试"
    ./demo/diag_inject_demo $param2
}

function save_rawdata_func
{
    echo "开始保存rawdata"
    ./demo/save_rawdata $param2
}

function stitch_func
{
    echo "拼接0,1,2,3路数据"
    ./demo/stitch_demo $param2
}

# 初始化变量  
param1=""  
param2=""  
  
# 定义一个函数来存储前三个参数  
store_params() {  
    if [ $# -ge 1 ]; then  
        param1=$1  
    fi 
    # 预留掩码操作
    #如果$2未设置或者设置为空，则使用 'sum_of_squares'的值
    # if [ -z "$2" ]; then  
        read_pipeline_id
        get_mask
        param2=$sum_of_squares
    # else  
        # # 通过脚本修改来实现掩码功能
        # ./tools/port_mask.sh $2
        # exit_status=$?
        # # 根据退出状态码进行判断
        # if [ $exit_status -ne 0 ]; then
        #     echo "port_mask.sh 脚本执行出错，当前脚本退出"
        #     exit $exit_status
        # fi
        # param2=$2 
        # rm "$pipeline_ids_file"
    # fi
}  

store_params "$@"  

if [ "$param1" = "ros2_sub" ]; then
    echo "ros2_sub 不操作VIO相关节点"
else
echo "reset vio"
    ./tools/cam_reset.sh
    cp -afr ./demo/lib_camsys/* /usr/hobot/lib/
fi


# 根据传入的参数调用不同的功能  
case $param1 in  
    "-h")  
        show_help  
        ;;  
    "demo")  
        camera_func  
        ;;
    "ros2_raw")
        ros2raw_func
        ;;	
    "rtsp")  
        rtsps_func  
        ;;  
    "jpg")  
        jpegenc_func  
        ;;  
    "parm")  
        getparm_func  
        ;;  
    "ros2_jpg")  
        ros2_jpg_func
        ;;  
    "ros2_yuv")  
        ros2_yuv_func 
        ;;  
    "diag")  
        diag_test_func
        ;;
    "rawdata")
        save_rawdata_func
       ;;
    "ros2_sub") 
        shift
        ros2_func_sub "$@" 
        ;;  
    "stitch")  
        stitch_func  
        ;;  
    *)  
        echo "无效的功能名称 $param1"  
        ;;  
esac
