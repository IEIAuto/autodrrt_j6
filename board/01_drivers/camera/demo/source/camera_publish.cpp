#ifdef SUPPORT_ROS2
#include "../include/camera_publish.h"

CCameraPublisher::CCameraPublisher(std::string name)
 :rclcpp::Node("Image_publisher")
{
  m_Publisher = this->create_publisher<sensor_msgs::msg::CompressedImage>(name, 2);
}

CCameraPublisher::~CCameraPublisher()
{
}

bool CCameraPublisher::Publisher(struct timespec stTime, unsigned char *pData, int nDatalen)
{
  sensor_msgs::msg::CompressedImage image_msg;
  // 使用 rclcpp::Time 构造函数正确设置时间戳
  rclcpp::Time ros_time(stTime.tv_sec, stTime.tv_nsec);
  image_msg.header.stamp = ros_time;
  image_msg.header.frame_id = m_szTopic; // 设置帧ID
  image_msg.data.resize(nDatalen);
  image_msg.format = "jpeg";

  std::memcpy(image_msg.data.data(), (unsigned char *)pData, image_msg.data.size()); // 填充压缩后的图像数据
  m_Publisher->publish(image_msg);       
 
  return true;
}
#endif