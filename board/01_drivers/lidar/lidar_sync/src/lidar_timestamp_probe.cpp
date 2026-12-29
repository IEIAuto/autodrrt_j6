#include <rclcpp/rclcpp.hpp>
#include <sensor_msgs/msg/point_cloud2.hpp>
#include <sensor_msgs/msg/point_field.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <sstream>
#include <string>
#include <vector>

class LidarTimestampProbe : public rclcpp::Node
{
public:
  LidarTimestampProbe()
  : Node("lidar_timestamp_probe")
  {
    sub_ = this->create_subscription<sensor_msgs::msg::PointCloud2>(
      "/rslidar_points",
      rclcpp::SensorDataQoS(),
      std::bind(&LidarTimestampProbe::cloudCallback, this, std::placeholders::_1));

    RCLCPP_INFO(this->get_logger(), "Subscribed to /rslidar_points");
  }

private:
  rclcpp::Subscription<sensor_msgs::msg::PointCloud2>::SharedPtr sub_;
  bool printed_fields_ = false;

  std::string datatypeToString(uint8_t datatype) const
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
    const std::string & name) const
  {
    for (const auto & field : msg.fields) {
      if (field.name == name) {
        return &field;
      }
    }
    return nullptr;
  }

  template<typename T>
  T readValue(const sensor_msgs::msg::PointCloud2 & msg, size_t point_index, uint32_t offset) const
  {
    T value{};
    const size_t byte_index = point_index * msg.point_step + offset;
    std::memcpy(&value, &msg.data[byte_index], sizeof(T));
    return value;
  }

  double getFieldAsDouble(
    const sensor_msgs::msg::PointCloud2 & msg,
    const sensor_msgs::msg::PointField & field,
    size_t point_index) const
  {
    switch (field.datatype) {
      case sensor_msgs::msg::PointField::FLOAT64:
        return readValue<double>(msg, point_index, field.offset);
      case sensor_msgs::msg::PointField::FLOAT32:
        return static_cast<double>(readValue<float>(msg, point_index, field.offset));
      case sensor_msgs::msg::PointField::UINT32:
        return static_cast<double>(readValue<uint32_t>(msg, point_index, field.offset));
      case sensor_msgs::msg::PointField::INT32:
        return static_cast<double>(readValue<int32_t>(msg, point_index, field.offset));
      case sensor_msgs::msg::PointField::UINT16:
        return static_cast<double>(readValue<uint16_t>(msg, point_index, field.offset));
      case sensor_msgs::msg::PointField::INT16:
        return static_cast<double>(readValue<int16_t>(msg, point_index, field.offset));
      case sensor_msgs::msg::PointField::UINT8:
        return static_cast<double>(readValue<uint8_t>(msg, point_index, field.offset));
      case sensor_msgs::msg::PointField::INT8:
        return static_cast<double>(readValue<int8_t>(msg, point_index, field.offset));
      default:
        return std::numeric_limits<double>::quiet_NaN();
    }
  }

  void cloudCallback(const sensor_msgs::msg::PointCloud2::SharedPtr msg)
  {
    const double frame_stamp =
      static_cast<double>(msg->header.stamp.sec) +
      static_cast<double>(msg->header.stamp.nanosec) * 1e-9;

    const size_t total_points =
      static_cast<size_t>(msg->width) * static_cast<size_t>(msg->height);

    RCLCPP_INFO(
      this->get_logger(),
      "Frame stamp = %.9f, width=%u, height=%u, total_points=%zu, point_step=%u",
      frame_stamp, msg->width, msg->height, total_points, msg->point_step);

    if (!printed_fields_) {
      std::ostringstream oss;
      oss << "Fields: ";
      for (const auto & f : msg->fields) {
        oss << "[name=" << f.name
            << ", offset=" << f.offset
            << ", datatype=" << datatypeToString(f.datatype)
            << ", count=" << f.count << "] ";
      }
      RCLCPP_INFO(this->get_logger(), "%s", oss.str().c_str());
      printed_fields_ = true;
    }

    const auto * ring_field = findField(*msg, "ring");
    const auto * ts_field = findField(*msg, "timestamp");

    if (ts_field == nullptr) {
      RCLCPP_WARN(this->get_logger(), "No 'timestamp' field found.");
      return;
    }

    RCLCPP_INFO(
      this->get_logger(),
      "timestamp field: offset=%u datatype=%s",
      ts_field->offset,
      datatypeToString(ts_field->datatype).c_str());

    if (ring_field != nullptr) {
      RCLCPP_INFO(
        this->get_logger(),
        "ring field: offset=%u datatype=%s",
        ring_field->offset,
        datatypeToString(ring_field->datatype).c_str());
    }

    double ts_min = std::numeric_limits<double>::max();
    double ts_max = std::numeric_limits<double>::lowest();

    for (size_t i = 0; i < total_points; ++i) {
      const double ts = getFieldAsDouble(*msg, *ts_field, i);
      if (std::isnan(ts)) {
        continue;
      }
      ts_min = std::min(ts_min, ts);
      ts_max = std::max(ts_max, ts);
    }

    RCLCPP_INFO(
      this->get_logger(),
      "timestamp range in this frame: min=%.9f max=%.9f span=%.9f",
      ts_min, ts_max, ts_max - ts_min);

    const size_t print_num = std::min<size_t>(10, total_points);

    for (size_t i = 0; i < print_num; ++i) {
      const double ts = getFieldAsDouble(*msg, *ts_field, i);
      const double delta = ts - frame_stamp;

      uint16_t ring = 0;
      if (ring_field != nullptr) {
        ring = readValue<uint16_t>(*msg, i, ring_field->offset);
      }

      RCLCPP_INFO(
        this->get_logger(),
        "Point[%zu]: ring=%u timestamp=%.9f  timestamp-frame_stamp=%.9f",
        i, ring, ts, delta);
    }
  }
};

int main(int argc, char ** argv)
{
  rclcpp::init(argc, argv);
  rclcpp::spin(std::make_shared<LidarTimestampProbe>());
  rclcpp::shutdown();
  return 0;
}