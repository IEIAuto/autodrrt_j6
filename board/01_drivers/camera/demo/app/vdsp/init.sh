#!/bin/sh
dsp_dir=/mnt/vdsp
echo $dsp_dir
dalay=100
echo -n $dsp_dir/bin/ > /sys/module/firmware_class/parameters/path
dsp_state=$(head -n 1 /sys/class/remoteproc/remoteproc1/state )
if [ ${dsp_state} == "running" ]; then                
   echo "start failed, dsp0 is running"
   return
fi 
dsp_state=$(head -n 1 /sys/class/remoteproc/remoteproc2/state )   
if [ ${dsp_state} == "running" ]; then                            
   echo "start failed, dsp1 is running"
   return                           
fi
dsp_state=$(head -n 1 /sys/class/remoteproc/remoteproc1/firmware )
if [ ${dsp_state} != "vdsp0" ]; then                
   echo vdsp0 > /sys/class/remoteproc/remoteproc1/firmware
fi

dsp_state=$(head -n 1 /sys/class/remoteproc/remoteproc1/state )
if [ ${dsp_state} == "running" ]; then 
   echo stop > /sys/class/remoteproc/remoteproc1/state  
fi
echo start > /sys/class/remoteproc/remoteproc1/state
usleep $dalay
dsp_state=$(head -n 1 /sys/class/remoteproc/remoteproc1/state )  
while [ ${dsp_state} != "running" ];
do
  usleep $dalay
  dsp_state=$(head -n 1 /sys/class/remoteproc/remoteproc1/state )
done
echo "vdsp0 state is \"${dsp_state}\""

dsp_state=$(head -n 1 /sys/class/remoteproc/remoteproc2/firmware )
if [ ${dsp_state} != "vdsp1" ]; then                           
   echo vdsp1 > /sys/class/remoteproc/remoteproc2/firmware     
fi                                       
dsp_state=$(head -n 1 /sys/class/remoteproc/remoteproc2/state )
                                      
if [ ${dsp_state} == "running" ]; then               
   echo stop >/sys/class/remoteproc/remoteproc2/state
fi                                                     

echo start >/sys/class/remoteproc/remoteproc2/state
usleep $dalay                                                       
dsp_state=$(head -n 1 /sys/class/remoteproc/remoteproc2/state )
                                    
while [ ${dsp_state} != "running" ];
do                                                   
  usleep $dalay                                                        
  dsp_state=$(head -n 1 /sys/class/remoteproc/remoteproc2/state )
done                                  
echo "vdsp1 state is \"${dsp_state}\""

echo "vdsp0/1 start completely!"
export HB_RPC_THREAD_PRIORITY=15
export HB_DSP_ENABLE_CONFIG_VDSP=false
export HB_DSP_WRITE_VDSP_LOG_TO_ARM=false
export HB_DSP_LOG_LEVEL=4
export HB_DSP_VDSP_LOG_LEVEL=2
export HB_DSP_CONNECT_RETRY_TIMES=3
export HB_DSP_CONNECT_RETRY_INTERVAL=100
export HB_DSP_RPMSG_RECV_TIMEOUT=200    
export HB_DSP_ENABLE_DUMP_LOG_FILE=true
export HB_DSP_LOG_FILE=/log/dsp_rpc.log
export LD_LIBRARY_PATH=$dsp_dir/lib:${LD_LIBRARY_PATH}
board_id=`cat /sys/class/socinfo/board_id`
if [ ${board_id} -eq '1554' -o ${board_id} -eq '1603' ]; then
  $dsp_dir/bin/dsp_relay_server 
else
  $dsp_dir/bin/dsp_relay_server &
fi
