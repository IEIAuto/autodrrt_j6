#pragma once

#include <memory>
#include <rclcpp/rclcpp.hpp>

#include "interface/ipc_can_manager.hpp"
#include "interface/can_frame.hpp"
#include "interface/chassis_can_interface.hpp"
#include "interface/radar_can_interface.hpp"

class RosCanBridge : public rclcpp::Node
{
public:
    RosCanBridge(const std::string & node_name,
                 const rclcpp::NodeOptions & node_options,
                 IpcCanManager& ipc);
    ~RosCanBridge() = default;

private:
    // void init_param();
    void pubOntimer();
    void dispatchFrame(const RosCanFrame& frame);

private:
    // double steering_angle_{0.0};
    // double goal_speed_{0.0};

    rclcpp::TimerBase::SharedPtr timer_;
    IpcCanManager& ipc_;

    std::shared_ptr<ChassisCanInterface> chassis_if_;
    std::shared_ptr<RadarCanInterface> radar_if_;
};