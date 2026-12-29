#include "interface/ros_can_bridge.hpp"
#include "interface/can_channel_def.hpp"

RosCanBridge::RosCanBridge(const std::string & node_name,
                           const rclcpp::NodeOptions & node_options,
                           IpcCanManager& ipc)
: rclcpp::Node(node_name, node_options),
  ipc_(ipc)
{
    // init_param();

    chassis_if_ = std::make_shared<ChassisCanInterface>(*this, ipc_);
    radar_if_   = std::make_shared<RadarCanInterface>(*this, ipc_);

    const auto duration_s = rclcpp::Duration::from_seconds(0.005);  // 5ms
    timer_ = rclcpp::create_timer(
        this, get_clock(), duration_s,
        std::bind(&RosCanBridge::pubOntimer, this));

    RCLCPP_INFO(this->get_logger(), "RosCanBridge dispatcher initialized");
}

// void RosCanBridge::init_param()
// {
//     goal_speed_ = declare_parameter("goal_speed", 1.0);
//     steering_angle_ = declare_parameter("steering_angle", 1.0);

//     RCLCPP_INFO(this->get_logger(),
//                 "[interface_node] goal_speed=%.3f steering_angle=%.3f",
//                 goal_speed_, steering_angle_);
// }

void RosCanBridge::pubOntimer()
{
    RosCanFrame frame{};

    while (ipc_.popRxFrame(frame))
    {
        dispatchFrame(frame);
    }
}

void RosCanBridge::dispatchFrame(const RosCanFrame& frame)
{
    switch (frame.channel)
    {
        case can_channel::CHASSIS:
            chassis_if_->handleRxFrame(frame);
            break;

        case can_channel::RADAR:
            radar_if_->handleRxFrame(frame);
            break;

        default:
            RCLCPP_WARN_THROTTLE(
                this->get_logger(),
                *this->get_clock(),
                2000,
                "Unhandled frame: channel=%u can_id=0x%X dlc=%u",
                frame.channel, frame.can_id, frame.dlc);
            break;
    }
}