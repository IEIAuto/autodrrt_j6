#pragma once

#include <array>
#include <cmath>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>

#include <rclcpp/rclcpp.hpp>
#include <geometry_msgs/msg/twist.hpp>
#include <geometry_msgs/msg/transform_stamped.hpp>
#include <nav_msgs/msg/odometry.hpp>
#include <tf2/LinearMath/Quaternion.h>
#include <tf2_geometry_msgs/tf2_geometry_msgs.hpp>
#include <tf2_ros/transform_broadcaster.h>

#include "interface/can_frame.hpp"
#include "interface/ipc_can_manager.hpp"

class ChassisCanInterface
{
public:
    ChassisCanInterface(rclcpp::Node& node, IpcCanManager& ipc);

    void handleRxFrame(const RosCanFrame& frame);

private:
    void cmdVelCallback(const geometry_msgs::msg::Twist::SharedPtr msg);
    void controlTxTimerCallback();

    RosCanFrame buildCmdVelFrame(const geometry_msgs::msg::Twist& cmd_vel) const;

    void handleChassisStatusFrame(const RosCanFrame& frame);
    void publishOdometry(double v_x, double v_theta, const rclcpp::Time& stamp);
    void publishTf(const nav_msgs::msg::Odometry& odom);

    // uint8_t checksum(const uint8_t* data, uint8_t len) const;
    uint8_t crc8Calc(const uint8_t* data, uint8_t len) const;
    int16_t saturateInt16(double value) const;

    void updateCmdVelRateStat(bool push_ok);
    void updateControlTxRateStat(bool push_ok);

private:
    rclcpp::Node& node_;
    IpcCanManager& ipc_;

    rclcpp::Subscription<geometry_msgs::msg::Twist>::SharedPtr sub_cmd_vel_;
    rclcpp::Publisher<nav_msgs::msg::Odometry>::SharedPtr pub_odom_;
    rclcpp::TimerBase::SharedPtr control_tx_timer_;

    std::unique_ptr<tf2_ros::TransformBroadcaster> tf_broadcaster_;

    std::mutex cmd_vel_mutex_;
    geometry_msgs::msg::Twist latest_cmd_vel_;
    rclcpp::Time latest_cmd_vel_time_;
    bool has_cmd_vel_{false};

    std::mutex odom_mutex_;
    double x_{0.0};
    double y_{0.0};
    double yaw_{0.0};
    rclcpp::Time last_odom_time_;

    bool enable_odom_pub_{true};
    bool enable_tf_pub_{false};
    bool send_zero_when_timeout_{true};

    double control_send_rate_hz_{50.0};
    double cmd_vel_timeout_sec_{0.5};

    std::string odom_frame_id_{"odom"};
    std::string base_frame_id_{"base_link"};

    bool cmd_vel_stat_started_{false};
    uint64_t cmd_vel_rx_count_{0};
    uint64_t cmd_vel_push_count_{0};
    rclcpp::Time cmd_vel_stat_start_time_;

    bool control_tx_stat_started_{false};
    uint64_t control_tx_count_{0};
    uint64_t control_tx_fail_count_{0};
    rclcpp::Time control_tx_stat_start_time_;

    static constexpr uint32_t CHASSIS_STATUS_CAN_ID = 0x100;
    static constexpr uint32_t CHASSIS_CMD_CAN_ID    = 0x101;

    const std::array<double, 36> ODOM_POSE_COVARIANCE = {{
        1e-3, 0, 0, 0, 0, 0,
        0, 1e-3, 0, 0, 0, 0,
        0, 0, 1e6, 0, 0, 0,
        0, 0, 0, 1e6, 0, 0,
        0, 0, 0, 0, 1e6, 0,
        0, 0, 0, 0, 0, 1e3
    }};

    const std::array<double, 36> ODOM_TWIST_COVARIANCE = {{
        1e-3, 0, 0, 0, 0, 0,
        0, 1e-3, 0, 0, 0, 0,
        0, 0, 1e6, 0, 0, 0,
        0, 0, 0, 1e6, 0, 0,
        0, 0, 0, 0, 1e6, 0,
        0, 0, 0, 0, 0, 1e3
    }};
};