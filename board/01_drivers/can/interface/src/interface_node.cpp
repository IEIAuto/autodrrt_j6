#include <rclcpp/rclcpp.hpp>
#include "interface/ipc_can_manager.hpp"
#include "interface/ros_can_bridge.hpp"

int main(int argc, char * argv[])
{
    rclcpp::init(argc, argv);

    rclcpp::NodeOptions node_options;
    IpcCanManager ipc;

    if (!ipc.init()) {
        RCLCPP_ERROR(rclcpp::get_logger("main"), "IPC CAN init failed! argc = %d", argc);
        return -1;
    }

    if (!ipc.start()) {
        RCLCPP_ERROR(rclcpp::get_logger("main"), "IPC CAN start failed! argc = %d", argc);
        return -1;
    }

    auto node = std::make_shared<RosCanBridge>("interface_node", node_options, ipc);

    rclcpp::spin(node);
    rclcpp::shutdown();
    return 0;
}