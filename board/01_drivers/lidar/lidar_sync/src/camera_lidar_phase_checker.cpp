#include <rclcpp/rclcpp.hpp>
#include <sensor_msgs/msg/image.hpp>
#include <sensor_msgs/msg/point_cloud2.hpp>
#include <sensor_msgs/msg/point_field.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <deque>
#include <limits>
#include <numeric>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

class CameraLidarPhaseChecker : public rclcpp::Node
{
public:
  CameraLidarPhaseChecker()
  : Node("camera_lidar_phase_checker")
  {
    camera_topic_ = this->declare_parameter<std::string>("camera_topic", "/cam4/image_nv12");
    lidar_topic_ = this->declare_parameter<std::string>("lidar_topic", "/rslidar_points");
    analysis_interval_sec_ = this->declare_parameter<double>("analysis_interval_sec", 10.0);
    max_camera_samples_ = this->declare_parameter<int>("max_camera_samples", 2000);
    max_lidar_samples_ = this->declare_parameter<int>("max_lidar_samples", 1000);
    current_lpwm_offset_sec_ = this->declare_parameter<double>("current_lpwm_offset_sec", 0.0);

    cam_sub_ = this->create_subscription<sensor_msgs::msg::Image>(
      camera_topic_,
      rclcpp::SensorDataQoS(),
      std::bind(&CameraLidarPhaseChecker::cameraCallback, this, std::placeholders::_1));

    lidar_sub_ = this->create_subscription<sensor_msgs::msg::PointCloud2>(
      lidar_topic_,
      rclcpp::SensorDataQoS(),
      std::bind(&CameraLidarPhaseChecker::lidarCallback, this, std::placeholders::_1));

    timer_ = this->create_wall_timer(
      std::chrono::milliseconds(static_cast<int>(analysis_interval_sec_ * 1000.0)),
      std::bind(&CameraLidarPhaseChecker::analyze, this));

    RCLCPP_INFO(this->get_logger(), "camera_topic: %s", camera_topic_.c_str());
    RCLCPP_INFO(this->get_logger(), "lidar_topic: %s", lidar_topic_.c_str());
    RCLCPP_INFO(this->get_logger(), "analysis_interval_sec: %.3f", analysis_interval_sec_);
    RCLCPP_INFO(this->get_logger(), "current_lpwm_offset_sec: %.9f", current_lpwm_offset_sec_);
  }

private:
  struct LidarSample
  {
    double frame_stamp{0.0};
    double ts_min{0.0};
    double ts_max{0.0};
    double ref_time{0.0};
    double span{0.0};
  };

  rclcpp::Subscription<sensor_msgs::msg::Image>::SharedPtr cam_sub_;
  rclcpp::Subscription<sensor_msgs::msg::PointCloud2>::SharedPtr lidar_sub_;
  rclcpp::TimerBase::SharedPtr timer_;

  std::string camera_topic_;
  std::string lidar_topic_;
  double analysis_interval_sec_{10.0};
  int max_camera_samples_{2000};
  int max_lidar_samples_{1000};
  double current_lpwm_offset_sec_{0.0};

  std::deque<double> camera_times_;
  std::deque<LidarSample> lidar_samples_;

  bool printed_lidar_fields_{false};

  static double stampToSec(const builtin_interfaces::msg::Time & stamp)
  {
    return static_cast<double>(stamp.sec) + static_cast<double>(stamp.nanosec) * 1e-9;
  }

  static double wrapToPeriod(double x, double period)
  {
    if (period <= 0.0) {
      return x;
    }
    double y = std::fmod(x, period);
    if (y < 0.0) {
      y += period;
    }
    return y;
  }

  static double wrapToHalfPeriod(double x, double period)
  {
    if (period <= 0.0) {
      return x;
    }
    double y = std::fmod(x + period / 2.0, period);
    if (y < 0.0) {
      y += period;
    }
    return y - period / 2.0;
  }

  static double median(std::vector<double> v)
  {
    if (v.empty()) {
      return std::numeric_limits<double>::quiet_NaN();
    }
    std::sort(v.begin(), v.end());
    const size_t n = v.size();
    if (n % 2 == 1) {
      return v[n / 2];
    }
    return 0.5 * (v[n / 2 - 1] + v[n / 2]);
  }

  static double percentile(std::vector<double> v, double p)
  {
    if (v.empty()) {
      return std::numeric_limits<double>::quiet_NaN();
    }
    std::sort(v.begin(), v.end());
    const double idx = p * static_cast<double>(v.size() - 1);
    const size_t lo = static_cast<size_t>(std::floor(idx));
    const size_t hi = static_cast<size_t>(std::ceil(idx));
    if (lo == hi) {
      return v[lo];
    }
    const double w = idx - static_cast<double>(lo);
    return v[lo] * (1.0 - w) + v[hi] * w;
  }

  static std::vector<double> diffs(const std::deque<double> & seq)
  {
    std::vector<double> out;
    if (seq.size() < 2) {
      return out;
    }
    out.reserve(seq.size() - 1);
    for (size_t i = 1; i < seq.size(); ++i) {
      out.push_back(seq[i] - seq[i - 1]);
    }
    return out;
  }

  const sensor_msgs::msg::PointField * findField(
    const sensor_msgs::msg::PointCloud2 & msg, const std::string & name) const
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

  static std::string vecToString(const std::vector<double> & v, int precision = 6)
  {
    std::ostringstream oss;
    oss.setf(std::ios::fixed);
    oss.precision(precision);
    oss << "[";
    for (size_t i = 0; i < v.size(); ++i) {
      oss << v[i];
      if (i + 1 < v.size()) {
        oss << ", ";
      }
    }
    oss << "]";
    return oss.str();
  }

  static std::vector<int> kmeans1dAssign(
    const std::vector<double> & values,
    std::vector<double> & centers,
    int max_iters = 50)
  {
    std::vector<int> labels(values.size(), 0);
    if (values.empty() || centers.empty()) {
      return labels;
    }

    for (int iter = 0; iter < max_iters; ++iter) {
      bool changed = false;

      for (size_t i = 0; i < values.size(); ++i) {
        double best_dist = std::numeric_limits<double>::max();
        int best_k = 0;
        for (size_t k = 0; k < centers.size(); ++k) {
          double d = std::abs(values[i] - centers[k]);
          if (d < best_dist) {
            best_dist = d;
            best_k = static_cast<int>(k);
          }
        }
        if (labels[i] != best_k) {
          labels[i] = best_k;
          changed = true;
        }
      }

      std::vector<double> sum(centers.size(), 0.0);
      std::vector<int> count(centers.size(), 0);
      for (size_t i = 0; i < values.size(); ++i) {
        sum[labels[i]] += values[i];
        count[labels[i]] += 1;
      }

      for (size_t k = 0; k < centers.size(); ++k) {
        if (count[k] > 0) {
          centers[k] = sum[k] / static_cast<double>(count[k]);
        }
      }

      if (!changed) {
        break;
      }
    }

    return labels;
  }

  static std::vector<double> clusterCenters1d(const std::vector<double> & values, int k)
  {
    std::vector<double> centers;
    if (values.empty() || k <= 0) {
      return centers;
    }

    std::vector<double> sorted = values;
    std::sort(sorted.begin(), sorted.end());

    centers.reserve(static_cast<size_t>(k));
    for (int i = 0; i < k; ++i) {
      size_t idx = static_cast<size_t>(
        std::round((static_cast<double>(i) + 0.5) * (sorted.size() - 1) / static_cast<double>(k)));
      centers.push_back(sorted[idx]);
    }

    auto labels = kmeans1dAssign(values, centers);

    std::vector<std::pair<double, int>> zipped;
    for (size_t i = 0; i < centers.size(); ++i) {
      zipped.emplace_back(centers[i], static_cast<int>(i));
    }
    std::sort(zipped.begin(), zipped.end());

    std::vector<double> ordered_centers;
    ordered_centers.reserve(zipped.size());
    for (const auto & p : zipped) {
      ordered_centers.push_back(p.first);
    }
    return ordered_centers;
  }

  int nearestClusterIndex(double value, const std::vector<double> & centers) const
  {
    int best_idx = 0;
    double best_dist = std::numeric_limits<double>::max();
    for (size_t i = 0; i < centers.size(); ++i) {
      const double d = std::abs(value - centers[i]);
      if (d < best_dist) {
        best_dist = d;
        best_idx = static_cast<int>(i);
      }
    }
    return best_idx;
  }

  void cameraCallback(const sensor_msgs::msg::Image::SharedPtr msg)
  {
    const double t_cam = stampToSec(msg->header.stamp);
    if (t_cam <= 0.0) {
      return;
    }

    camera_times_.push_back(t_cam);
    while (static_cast<int>(camera_times_.size()) > max_camera_samples_) {
      camera_times_.pop_front();
    }
  }

  void lidarCallback(const sensor_msgs::msg::PointCloud2::SharedPtr msg)
  {
    const auto * ts_field = findField(*msg, "timestamp");
    if (ts_field == nullptr) {
      RCLCPP_WARN_THROTTLE(
        this->get_logger(), *this->get_clock(), 3000,
        "No 'timestamp' field in lidar points.");
      return;
    }

    if (!printed_lidar_fields_) {
      std::ostringstream oss;
      oss << "Lidar fields: ";
      for (const auto & f : msg->fields) {
        oss << "[name=" << f.name
            << ", offset=" << f.offset
            << ", datatype=" << static_cast<int>(f.datatype)
            << ", count=" << f.count << "] ";
      }
      RCLCPP_INFO(this->get_logger(), "%s", oss.str().c_str());
      printed_lidar_fields_ = true;
    }

    const size_t total_points =
      static_cast<size_t>(msg->width) * static_cast<size_t>(msg->height);
    if (total_points == 0) {
      return;
    }

    double ts_min = std::numeric_limits<double>::max();
    double ts_max = std::numeric_limits<double>::lowest();

    for (size_t i = 0; i < total_points; ++i) {
      const double ts = getFieldAsDouble(*msg, *ts_field, i);
      if (std::isnan(ts) || !std::isfinite(ts)) {
        continue;
      }
      ts_min = std::min(ts_min, ts);
      ts_max = std::max(ts_max, ts);
    }

    if (!std::isfinite(ts_min) || !std::isfinite(ts_max) || ts_max < ts_min) {
      return;
    }

    LidarSample s;
    s.frame_stamp = stampToSec(msg->header.stamp);
    s.ts_min = ts_min;
    s.ts_max = ts_max;
    s.ref_time = 0.5 * (ts_min + ts_max);
    s.span = ts_max - ts_min;

    lidar_samples_.push_back(s);
    while (static_cast<int>(lidar_samples_.size()) > max_lidar_samples_) {
      lidar_samples_.pop_front();
    }
  }

  void analyze()
  {
    if (camera_times_.size() < 30 || lidar_samples_.size() < 10) {
      RCLCPP_INFO(
        this->get_logger(),
        "Waiting for more data... camera_samples=%zu lidar_samples=%zu",
        camera_times_.size(), lidar_samples_.size());
      return;
    }

    std::deque<double> lidar_ref_times;
    lidar_ref_times.resize(lidar_samples_.size());
    for (size_t i = 0; i < lidar_samples_.size(); ++i) {
      lidar_ref_times[i] = lidar_samples_[i].ref_time;
    }

    std::vector<double> cam_dt = diffs(camera_times_);
    std::vector<double> lidar_dt = diffs(lidar_ref_times);

    const double T_cam = median(cam_dt);
    const double T_lidar = median(lidar_dt);

    if (!std::isfinite(T_cam) || !std::isfinite(T_lidar) || T_cam <= 0.0 || T_lidar <= 0.0) {
      RCLCPP_WARN(this->get_logger(), "Invalid estimated periods.");
      return;
    }

    std::vector<double> scan_spans;
    scan_spans.reserve(lidar_samples_.size());
    for (const auto & s : lidar_samples_) {
      scan_spans.push_back(s.span);
    }

    std::vector<double> cam_phases;
    cam_phases.reserve(camera_times_.size());
    for (double t : camera_times_) {
      cam_phases.push_back(wrapToPeriod(t, T_lidar));
    }

    std::vector<double> lidar_phases;
    lidar_phases.reserve(lidar_samples_.size());
    for (const auto & s : lidar_samples_) {
      lidar_phases.push_back(wrapToPeriod(s.ref_time, T_lidar));
    }

    auto cam_centers = clusterCenters1d(cam_phases, 3);
    const double lidar_phase_center = median(lidar_phases);

    const int selected_cluster = nearestClusterIndex(lidar_phase_center, cam_centers);
    const double selected_center =
      cam_centers.empty() ? std::numeric_limits<double>::quiet_NaN() : cam_centers[selected_cluster];

    std::vector<double> selected_cam_times;
    selected_cam_times.reserve(camera_times_.size());

    for (size_t i = 0; i < camera_times_.size(); ++i) {
      const double phase = cam_phases[i];
      const int idx = nearestClusterIndex(phase, cam_centers);
      if (idx == selected_cluster) {
        selected_cam_times.push_back(camera_times_[i]);
      }
    }

    if (selected_cam_times.size() < 5) {
      RCLCPP_WARN(this->get_logger(), "Not enough camera samples in selected phase cluster.");
      return;
    }

    std::vector<double> errors;
    errors.reserve(lidar_samples_.size());

    size_t cam_idx = 0;
    for (const auto & s : lidar_samples_) {
      while (cam_idx + 1 < selected_cam_times.size() &&
             selected_cam_times[cam_idx + 1] < s.ref_time) {
        ++cam_idx;
      }

      double best_cam = selected_cam_times[cam_idx];
      double best_abs = std::abs(wrapToHalfPeriod(best_cam - s.ref_time, T_lidar));

      if (cam_idx + 1 < selected_cam_times.size()) {
        const double cand = selected_cam_times[cam_idx + 1];
        const double cand_abs = std::abs(wrapToHalfPeriod(cand - s.ref_time, T_lidar));
        if (cand_abs < best_abs) {
          best_cam = cand;
          best_abs = cand_abs;
        }
      }

      errors.push_back(wrapToHalfPeriod(best_cam - s.ref_time, T_lidar));
    }

    if (errors.empty()) {
      RCLCPP_WARN(this->get_logger(), "No valid camera-lidar matches.");
      return;
    }

    std::vector<double> abs_errors = errors;
    for (auto & e : abs_errors) {
      e = std::abs(e);
    }

    const double e_med = median(errors);
    const double e_p95_abs = percentile(abs_errors, 0.95);
    const double scan_span_med = median(scan_spans);
    const double scan_span_p95 = percentile(scan_spans, 0.95);

    const double recommended_correction = -e_med;
    const double recommended_new_offset = current_lpwm_offset_sec_ + recommended_correction;

    RCLCPP_INFO(this->get_logger(), "================ Phase Analysis ================");
    RCLCPP_INFO(this->get_logger(), "camera_topic = %s", camera_topic_.c_str());
    RCLCPP_INFO(this->get_logger(), "lidar_topic  = %s", lidar_topic_.c_str());
    RCLCPP_INFO(this->get_logger(), "camera_samples = %zu, lidar_samples = %zu",
      camera_times_.size(), lidar_samples_.size());

    RCLCPP_INFO(this->get_logger(), "T_cam   = %.9f s (%.3f Hz)", T_cam, 1.0 / T_cam);
    RCLCPP_INFO(this->get_logger(), "T_lidar = %.9f s (%.3f Hz)", T_lidar, 1.0 / T_lidar);

    RCLCPP_INFO(this->get_logger(), "scan_span median = %.9f s, p95 = %.9f s",
      scan_span_med, scan_span_p95);

    RCLCPP_INFO(this->get_logger(), "camera phase centers (sec in lidar period) = %s",
      vecToString(cam_centers, 9).c_str());
    RCLCPP_INFO(this->get_logger(), "lidar phase center = %.9f s", lidar_phase_center);
    RCLCPP_INFO(this->get_logger(), "selected camera cluster index = %d, center = %.9f s",
      selected_cluster, selected_center);

    RCLCPP_INFO(this->get_logger(), "phase error median = %.9f s", e_med);
    RCLCPP_INFO(this->get_logger(), "phase error p95(abs) = %.9f s", e_p95_abs);

    RCLCPP_INFO(this->get_logger(), "current_lpwm_offset_sec = %.9f s", current_lpwm_offset_sec_);
    RCLCPP_INFO(this->get_logger(), "recommended offset correction = %.9f s", recommended_correction);
    RCLCPP_INFO(this->get_logger(), "recommended new offset = %.9f s", recommended_new_offset);
    RCLCPP_INFO(this->get_logger(), "================================================");
  }
};

int main(int argc, char ** argv)
{
  rclcpp::init(argc, argv);
  rclcpp::spin(std::make_shared<CameraLidarPhaseChecker>());
  rclcpp::shutdown();
  return 0;
}

