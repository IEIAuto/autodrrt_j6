#include <ros/ros.h>
#include <std_msgs/String.h>
#include <iostream>

#include "interface/ipc_can_manager.hpp"


int main(int argc, char * argv[])
{
    ros::init(argc, argv, "interface_node");
    ros::NodeHandle nh;

    IpcCanManager ipc;
    if(!ipc.init()){
        ROS_ERROR("IPC CAN init failed!");
        return -1;
    }
    if(!ipc.init()){
        ROS_ERROR("IPC CAN start failed!");
        return -1;
    }
    ROS_INFO("J6 IPC&CAN function started");
    
    ros::spin();

    // ipc.stop();
    // ipc.deinit();
    ros::shutdown();
    return 0;
}
