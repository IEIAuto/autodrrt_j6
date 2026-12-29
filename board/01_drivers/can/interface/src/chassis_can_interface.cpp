#include "interface/chassis_can_interface.hpp"
#include "interface/can_channel_def.hpp"

#include <algorithm>
#include <chrono>
#include <cstring>
#include <limits>

namespace
{
constexpr double PI = 3.14159265358979323846;
}

ChassisCanInterface::ChassisCanInterface(rclcpp::Node& node, IpcCanManager& ipc)
: node_(node), ipc_(ipc)
{
    enable_odom_pub_ = node_.declare_parameter<bool>("chassis.enable_odom_pub", true);
    enable_tf_pub_ = node_.declare_parameter<bool>("chassis.enable_tf_pub", false);
    send_zero_when_timeout_ = node_.declare_parameter<bool>("chassis.send_zero_when_timeout", true);

    odom_frame_id_ = node_.declare_parameter<std::string>("chassis.odom_frame_id", "odom");
    base_frame_id_ = node_.declare_parameter<std::string>("chassis.base_frame_id", "base_link");

    control_send_rate_hz_ = node_.declare_parameter<double>("chassis.control_send_rate_hz", 50.0);
    cmd_vel_timeout_sec_ = node_.declare_parameter<double>("chassis.cmd_vel_timeout_sec", 0.5);

    if (control_send_rate_hz_ <= 0.0) {
        RCLCPP_WARN(
            node_.get_logger(),
            "[ChassisCanInterface] invalid control_send_rate_hz=%.3f, reset to 50Hz",
            control_send_rate_hz_);
        control_send_rate_hz_ = 50.0;
    }

    sub_cmd_vel_ = node_.create_subscription<geometry_msgs::msg::Twist>(
        "cmd_vel",
        rclcpp::QoS(10),
        std::bind(&ChassisCanInterface::cmdVelCallback, this, std::placeholders::_1));

    pub_odom_ = node_.create_publisher<nav_msgs::msg::Odometry>(
        "odom",
        rclcpp::QoS(50));

    if (enable_tf_pub_) {
        tf_broadcaster_ = std::make_unique<tf2_ros::TransformBroadcaster>(node_);
    }

    latest_cmd_vel_time_ = node_.now();
    last_odom_time_ = node_.now();

    const auto period_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::duration<double>(1.0 / control_send_rate_hz_));

    control_tx_timer_ = node_.create_wall_timer(
        period_ns,
        std::bind(&ChassisCanInterface::controlTxTimerCallback, this));

    RCLCPP_INFO(
        node_.get_logger(),
        "[ChassisCanInterface] initialized: cmd_vel -> CAN5 ID 0x101, "
        "status ID 0x100, control_send_rate=%.2fHz, timeout=%.3fs",
        control_send_rate_hz_,
        cmd_vel_timeout_sec_);
}

void ChassisCanInterface::cmdVelCallback(const geometry_msgs::msg::Twist::SharedPtr msg)
{
    {
        std::lock_guard<std::mutex> lock(cmd_vel_mutex_);
        latest_cmd_vel_ = *msg;
        latest_cmd_vel_time_ = node_.now();
        has_cmd_vel_ = true;
    }
    updateCmdVelRateStat(true);
}

void ChassisCanInterface::controlTxTimerCallback()
{
    geometry_msgs::msg::Twist cmd;
    bool valid_cmd = false;

    {
        std::lock_guard<std::mutex> lock(cmd_vel_mutex_);

        const double dt = (node_.now() - latest_cmd_vel_time_).seconds();

        if (has_cmd_vel_ && dt <= cmd_vel_timeout_sec_) {
            cmd = latest_cmd_vel_;
            valid_cmd = true;
        }
    }

    if (!valid_cmd) {
        if (!send_zero_when_timeout_) {
            updateControlTxRateStat(false);
            return;
        }

        cmd.linear.x = 0.0;
        cmd.angular.z = 0.0;
    }

    const auto frame = buildCmdVelFrame(cmd);
    const bool ok = ipc_.pushTxFrame(frame);

    if (!ok) {
        RCLCPP_ERROR_THROTTLE(
            node_.get_logger(),
            *node_.get_clock(),
            1000,
            "[CHASSIS TX] pushTxFrame failed, can_id=0x%X channel=%u",
            frame.can_id,
            frame.channel);
    }

    updateControlTxRateStat(ok);
}

RosCanFrame ChassisCanInterface::buildCmdVelFrame(
    const geometry_msgs::msg::Twist& cmd_vel) const
{
    RosCanFrame frame{};
    frame.channel = can_channel::CHASSIS;   // CAN5
    frame.can_id = CHASSIS_CMD_CAN_ID;      // 0x101
    frame.dlc = 8;

    std::memset(frame.data, 0, sizeof(frame.data));

    /*
     * 新版 0x101 协议：
     *
     * byte0: line_speed 高 8 位
     * byte1: line_speed 低 8 位
     * byte2: 0x00
     * byte3: 0x00
     * byte4: angular_speed 高 8 位
     * byte5: angular_speed 低 8 位
     * byte6: 0x00
     * byte7: checksum(byte0 ~ byte6)
     *
     * line_speed    = linear.x  * 1000, 单位 mm/s
     * angular_speed = angular.z * 1000, 单位 0.001 rad/s
     */

    const int16_t line_speed = saturateInt16(cmd_vel.linear.x * 1000.0);

    const int16_t angular_speed = saturateInt16(cmd_vel.angular.z * 1000.0);

    /*
     * 保留 int16_t -> uint16_t 转换。
     * 这样负数会以 16 位补码形式拆成高低字节，避免直接对有符号负数右移。
     */
    const uint16_t line_raw = static_cast<uint16_t>(line_speed);
    const uint16_t angular_raw = static_cast<uint16_t>(angular_speed);

    frame.data[0] = static_cast<uint8_t>((line_raw >> 8) & 0xFF);
    frame.data[1] = static_cast<uint8_t>(line_raw & 0xFF);
    frame.data[2] = 0x00;
    frame.data[3] = 0x00;
    frame.data[4] = static_cast<uint8_t>((angular_raw >> 8) & 0xFF);
    frame.data[5] = static_cast<uint8_t>(angular_raw & 0xFF);
    frame.data[6] = 0x00;
    // frame.data[7] = checksum(frame.data, 7);
    frame.data[7] = crc8Calc(frame.data, 7);

    RCLCPP_DEBUG(
        node_.get_logger(),
        "[CHASSIS TX 0x101] vx=%.3f wz=%.3f raw_line=%d raw_angular=%d "
        "data=%02X %02X %02X %02X %02X %02X %02X %02X",
        cmd_vel.linear.x,
        cmd_vel.angular.z,
        line_speed,
        angular_speed,
        frame.data[0],
        frame.data[1],
        frame.data[2],
        frame.data[3],
        frame.data[4],
        frame.data[5],
        frame.data[6],
        frame.data[7]);

    return frame;
}

void ChassisCanInterface::handleRxFrame(const RosCanFrame& frame)
{
    if (frame.channel != can_channel::CHASSIS) {
        return;
    }

    if (frame.can_id != CHASSIS_STATUS_CAN_ID) {
        return;
    }

    if (frame.dlc < 8) {
        RCLCPP_WARN_THROTTLE(
            node_.get_logger(),
            *node_.get_clock(),
            1000,
            "[CHASSIS RX] invalid dlc=%u for can_id=0x%X",
            frame.dlc,
            frame.can_id);
        return;
    }

    handleChassisStatusFrame(frame);
}

void ChassisCanInterface::handleChassisStatusFrame(const RosCanFrame& frame)
{
    /*
     * 这里暂时保留之前的 0x100 状态解析：
     *
     * data[1..2] -> line velocity, /1000 -> m/s
     * data[3..4] -> angular velocity, /1000 -> rad/s
     *
     * 如果底盘 0x100 上传协议也跟着改了，
     * 后续需要只改这里的字节映射。
     */
    const rclcpp::Time current_time = node_.now();

    const int16_t vel_line_x = static_cast<int16_t>((static_cast<uint16_t>(frame.data[1]) << 8) | static_cast<uint16_t>(frame.data[2]));
    const int16_t vel_angular_z = static_cast<int16_t>((static_cast<uint16_t>(frame.data[3]) << 8) | static_cast<uint16_t>(frame.data[4]));

    const double v_x = static_cast<double>(vel_line_x) / 1000.0;
    const double v_theta = static_cast<double>(vel_angular_z) / 1000.0;

    publishOdometry(v_x, v_theta, current_time);

    RCLCPP_DEBUG(
        node_.get_logger(),
        "[CHASSIS RX 0x100] v_x=%.3f v_theta=%.3f",
        v_x,
        v_theta);
}

void ChassisCanInterface::publishOdometry(
    double v_x,
    double v_theta,
    const rclcpp::Time& stamp)
{
    std::lock_guard<std::mutex> lock(odom_mutex_);

    double dt = (stamp - last_odom_time_).seconds();

    if (dt < 0.0 || dt > 1.0) {
        dt = 0.0;
    }

    yaw_ += v_theta * dt;
    x_ += v_x * dt * std::cos(yaw_);
    y_ += v_x * dt * std::sin(yaw_);

    nav_msgs::msg::Odometry odom;
    odom.header.stamp = stamp;
    odom.header.frame_id = odom_frame_id_;
    odom.child_frame_id = base_frame_id_;

    odom.pose.pose.position.x = x_;
    odom.pose.pose.position.y = y_;
    odom.pose.pose.position.z = 0.0;

    tf2::Quaternion q;
    q.setRPY(0.0, 0.0, yaw_);
    odom.pose.pose.orientation = tf2::toMsg(q);

    odom.twist.twist.linear.x = v_x;
    odom.twist.twist.angular.z = v_theta;

    odom.pose.covariance = ODOM_POSE_COVARIANCE;
    odom.twist.covariance = ODOM_TWIST_COVARIANCE;

    if (enable_odom_pub_) {
        pub_odom_->publish(odom);
    }

    if (enable_tf_pub_ && tf_broadcaster_) {
        publishTf(odom);
    }

    last_odom_time_ = stamp;
}

void ChassisCanInterface::publishTf(const nav_msgs::msg::Odometry& odom)
{
    if (!tf_broadcaster_) {
        return;
    }

    geometry_msgs::msg::TransformStamped t;

    t.header.stamp = odom.header.stamp;
    t.header.frame_id = odom.header.frame_id;
    t.child_frame_id = odom.child_frame_id;

    t.transform.translation.x = odom.pose.pose.position.x;
    t.transform.translation.y = odom.pose.pose.position.y;
    t.transform.translation.z = 0.0;
    t.transform.rotation = odom.pose.pose.orientation;

    tf_broadcaster_->sendTransform(t);
}

// uint8_t ChassisCanInterface::checksum(const uint8_t* data, uint8_t len) const
// {
//     uint8_t sum = 0;

//     for (uint8_t i = 0; i < len; ++i) {
//         sum += data[i];
//     }

//     return sum;
// }

uint8_t ChassisCanInterface::crc8Calc(const uint8_t* data, uint8_t len) const
{
    uint8_t bit0 = 0;
    uint8_t cbit = 0;
    uint8_t byte = 0;
    uint8_t temp = 0;

    for (uint8_t j = 0; j < len; ++j)
    {
        byte = data[j];

        for (uint8_t i = 0; i < 8; ++i)
        {
            cbit = temp & 0x01;
            bit0 = byte & 0x01;

            temp = temp >> 1;

            if (cbit ^ bit0)
            {
                temp ^= 0x8c;
            }

            byte >>= 1;
        }
    }

    return temp;
}

int16_t ChassisCanInterface::saturateInt16(double value) const
{
    if (value > static_cast<double>(std::numeric_limits<int16_t>::max())) {
        return std::numeric_limits<int16_t>::max();
    }

    if (value < static_cast<double>(std::numeric_limits<int16_t>::min())) {
        return std::numeric_limits<int16_t>::min();
    }

    return static_cast<int16_t>(value);
}

void ChassisCanInterface::updateCmdVelRateStat(bool push_ok)
{
    (void)push_ok;

    const auto now = node_.now();

    if (!cmd_vel_stat_started_) {
        cmd_vel_stat_started_ = true;
        cmd_vel_stat_start_time_ = now;
        cmd_vel_rx_count_ = 0;
        cmd_vel_push_count_ = 0;
    }

    cmd_vel_rx_count_++;
    cmd_vel_push_count_++;

    const double elapsed = (now - cmd_vel_stat_start_time_).seconds();

    if (elapsed >= 1.0) {
        RCLCPP_INFO(
            node_.get_logger(),
            "[CHASSIS CMD_VEL RATE] cmd_vel_rx=%.2f Hz, rx_count=%llu",
            static_cast<double>(cmd_vel_rx_count_) / elapsed,
            static_cast<unsigned long long>(cmd_vel_rx_count_));

        cmd_vel_rx_count_ = 0;
        cmd_vel_push_count_ = 0;
        cmd_vel_stat_start_time_ = now;
    }
}

void ChassisCanInterface::updateControlTxRateStat(bool push_ok)
{
    const auto now = node_.now();

    if (!control_tx_stat_started_) {
        control_tx_stat_started_ = true;
        control_tx_stat_start_time_ = now;
        control_tx_count_ = 0;
        control_tx_fail_count_ = 0;
    }

    if (push_ok) {
        control_tx_count_++;
    } else {
        control_tx_fail_count_++;
    }

    const double elapsed = (now - control_tx_stat_start_time_).seconds();

    if (elapsed >= 1.0) {
        RCLCPP_INFO(
            node_.get_logger(),
            "[CHASSIS CAN TX RATE] can_push=%.2f Hz, push_count=%llu, fail_count=%llu",
            static_cast<double>(control_tx_count_) / elapsed,
            static_cast<unsigned long long>(control_tx_count_),
            static_cast<unsigned long long>(control_tx_fail_count_));

        control_tx_count_ = 0;
        control_tx_fail_count_ = 0;
        control_tx_stat_start_time_ = now;
    }
}