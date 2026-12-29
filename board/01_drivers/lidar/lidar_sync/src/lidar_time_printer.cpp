#include <rclcpp/rclcpp.hpp>
#include <sensor_msgs/msg/point_cloud2.hpp>
#include <sensor_msgs/point_cloud2_iterator.hpp>

#include <iomanip>
#include <sstream>
#include <string>
#include <vector>
#include <algorithm>
#include <cstdint>
#include <cstring>

class LidarTimePrinter : public rclcpp::Node
{
public:
  LidarTimePrinter()
  : Node("lidar_time_printer")
  {
    sub_ = this->create_subscription<sensor_msgs::msg::PointCloud2>(
      "/rslidar_points",
      rclcpp::SensorDataQoS(),
      std::bind(&LidarTimePrinter::cloudCallback, this, std::placeholders::_1));

    RCLCPP_INFO(this->get_logger(), "lidar_time_printer started, subscribing to /rslidar_points");
  }

private:
  rclcpp::Subscription<sensor_msgs::msg::PointCloud2>::SharedPtr sub_;
  bool printed_field_info_ = false;

  std::string datatypeToString(uint8_t datatype)
  {
    switch (datatype) {
      case sensor_msgs::msg::PointField::INT8: return "INT8";
      case sensor_msgs::msg::PointField::UINT8: return "UINT8";
      case sensor_msgs::msg::PointField::INT16: return "INT16";
      case sensor_msgs::msg::PointField::UINT16: return "UINT16";
      case sensor_msgs::msg::PointField::INT32: return "INT32";
      case sensor_msgs::msg::PointField::UINT32: return "UINT32";
      case sensor_msgs::msg::PointField::FLOAT32: return "FLOAT32";
      case sensor_msgs::msg::PointField::FLOAT64: return "FLOAT64";
      default: return "UNKNOWN";
    }
  }

  const sensor_msgs::msg::PointField * findField(
    const sensor_msgs::msg::PointCloud2 & msg,
    const std::vector<std::string> & candidate_names)
  {
    for (const auto & name : candidate_names) {
      for (const auto & field : msg.fields) {
        if (field.name == name) {
          return &field;
        }
      }
    }
    return nullptr;
  }

  template<typename T>
  T readFieldValue(const sensor_msgs::msg::PointCloud2 & msg, size_t point_index, uint32_t offset)
  {
    T value{};
    const size_t byte_index = point_index * msg.point_step + offset;
    std::memcpy(&value, &msg.data[byte_index], sizeof(T));
    return value;
  }

  double getPointTimeAsDouble(
    const sensor_msgs::msg::PointCloud2 & msg,
    const sensor_msgs::msg::PointField & field,
    size_t point_index)
  {
    switch (field.datatype) {
      case sensor_msgs::msg::PointField::FLOAT32:
        return static_cast<double>(readFieldValue<float>(msg, point_index, field.offset));
      case sensor_msgs::msg::PointField::FLOAT64:
        return readFieldValue<double>(msg, point_index, field.offset);
      case sensor_msgs::msg::PointField::UINT32:
        return static_cast<double>(readFieldValue<uint32_t>(msg, point_index, field.offset));
      case sensor_msgs::msg::PointField::INT32:
        return static_cast<double>(readFieldValue<int32_t>(msg, point_index, field.offset));
      case sensor_msgs::msg::PointField::UINT16:
        return static_cast<double>(readFieldValue<uint16_t>(msg, point_index, field.offset));
      case sensor_msgs::msg::PointField::INT16:
        return static_cast<double>(readFieldValue<int16_t>(msg, point_index, field.offset));
      case sensor_msgs::msg::PointField::UINT8:
        return static_cast<double>(readFieldValue<uint8_t>(msg, point_index, field.offset));
      case sensor_msgs::msg::PointField::INT8:
        return static_cast<double>(readFieldValue<int8_t>(msg, point_index, field.offset));
      default:
        return std::numeric_limits<double>::quiet_NaN();
    }
  }

  void cloudCallback(const sensor_msgs::msg::PointCloud2::SharedPtr msg)
  {
    const double frame_time =
      static_cast<double>(msg->header.stamp.sec) +
      static_cast<double>(msg->header.stamp.nanosec) * 1e-9;

    RCLCPP_INFO(
      this->get_logger(),
      "Frame stamp: %.9f s, points: %u, width: %u, height: %u, point_step: %u",
      frame_time, msg->width * msg->height, msg->width, msg->height, msg->point_step);

    if (!printed_field_info_) {
      std::ostringstream oss;
      oss << "PointCloud2 fields: ";
      for (size_t i = 0; i < msg->fields.size(); ++i) {
        const auto & f = msg->fields[i];
        oss << "[" << i
            << "] name=" << f.name
            << ", offset=" << f.offset
            << ", datatype=" << datatypeToString(f.datatype)
            << ", count=" << f.count << "; ";
      }
      RCLCPP_INFO(this->get_logger(), "%s", oss.str().c_str());
      printed_field_info_ = true;
    }

    // 自动查找每点时间字段
    const std::vector<std::string> candidates = {"timestamp", "time", "t"};
    const auto * time_field = findField(*msg, candidates);

    if (!time_field) {
      RCLCPP_WARN_THROTTLE(
        this->get_logger(),
        *this->get_clock(),
        3000,
        "No per-point time field found. Checked: timestamp / time / t");
      return;
    }

    RCLCPP_INFO_THROTTLE(
      this->get_logger(),
      *this->get_clock(),
      3000,
      "Per-point time field found: name=%s, offset=%u, datatype=%s",
      time_field->name.c_str(),
      time_field->offset,
      datatypeToString(time_field->datatype).c_str());

    const size_t total_points = static_cast<size_t>(msg->width) * static_cast<size_t>(msg->height);
    const size_t print_num = std::min<size_t>(5, total_points);

    for (size_t i = 0; i < print_num; ++i) {
      double pt_time = getPointTimeAsDouble(*msg, *time_field, i);

      if (std::isnan(pt_time)) {
        RCLCPP_WARN(this->get_logger(), "Point[%zu] time read failed", i);
        continue;
      }

      RCLCPP_INFO(
        this->get_logger(),
        "Point[%zu] %s = %.9f",
        i,
        time_field->name.c_str(),
        pt_time);
    }
  }
};

int main(int argc, char ** argv)
{
  rclcpp::init(argc, argv);
  rclcpp::spin(std::make_shared<LidarTimePrinter>());
  rclcpp::shutdown();
  return 0;
}