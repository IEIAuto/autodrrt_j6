#include "rclcpp/rclcpp.hpp"
#include "geometry_msgs/msg/twist.hpp"

using namespace std::chrono_literals;

class CmdVelPublisher : public rclcpp::Node
{
public:
    CmdVelPublisher() : Node("cmd_vel_test")
    {
        publisher_ = this->create_publisher<geometry_msgs::msg::Twist>("/cmd_vel", 10);

        timer_ = this->create_wall_timer(
            20ms, std::bind(&CmdVelPublisher::timer_callback, this));

        RCLCPP_INFO(this->get_logger(), "cmd_vel test node started");
    }

private:
    void timer_callback()
    {
        geometry_msgs::msg::Twist msg;

        // 线速度（前进
        msg.linear.x = 0.2;

        // 角速度（旋转）
        msg.angular.z = 0.1;

        publisher_->publish(msg);

        // RCLCPP_INFO(this->get_logger(), "Publishing cmd_vel: linear=%.2f angular=%.2f",
        //             msg.linear.x, msg.angular.z);
        RCLCPP_INFO_THROTTLE(this->get_logger(),*this->get_clock(),1000,
            "Publishing cmd_vel: linear=%.2f angular=%.2f",msg.linear.x, msg.angular.z);
    }

    rclcpp::Publisher<geometry_msgs::msg::Twist>::SharedPtr publisher_;
    rclcpp::TimerBase::SharedPtr timer_;
};

int main(int argc, char **argv)
{
    rclcpp::init(argc, argv);
    rclcpp::spin(std::make_shared<CmdVelPublisher>());
    rclcpp::shutdown();
    return 0;
}
