// Copyright (c) 2026 Horizon Robotics.All Rights Reserved.
//
// The material in this file is confidential and contains trade secrets
// of Horizon Robotics Inc. This is proprietary information owned by
// Horizon Robotics Inc. No part of this work may be disclosed,
// reproduced, copied, transmitted, or used in any way for any purpose,
// without the express written permission of Horizon Robotics Inc.

// YOLOv7 detection C++ sample for J6.
//
// Pipeline:
//   NV12 frame -> Horizon VP RoiResize letterbox(640x640)
//   -> Horizon DNN inference -> YOLOv7 anchor decode -> class-aware NMS
//   -> visualization.

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <climits>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <sstream>
#include <string>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#include <utility>
#include <vector>

#include "gflags/gflags.h"
#include "hlog/logging.h"
#include "hobot/dnn/hb_dnn.h"
#include "hobot/hb_ucp.h"
#include "hobot/hb_ucp_sys.h"
#include "hobot/vp/hb_vp.h"
#include "hobot/vp/hb_vp_roi_resize.h"
#include "opencv2/core/mat.hpp"
#include "opencv2/imgcodecs.hpp"
#include "opencv2/imgproc.hpp"

DEFINE_string(model_file, "", "YOLOv7 model file(.hbm) path");
DEFINE_string(image_file, "", "Single input image path");
DEFINE_string(image_dir, "", "Input image directory for loop inference");
DEFINE_string(yuv_file, "", "Single raw NV12 input file path");
DEFINE_int32(yuv_width, 0, "Raw NV12 input width");
DEFINE_int32(yuv_height, 0, "Raw NV12 input height");
DEFINE_string(output_image, "yolov7_result.jpg",
              "Output image path for single-image mode");
DEFINE_string(output_dir, "./results",
              "Output directory for directory/loop mode");
DEFINE_string(output_json, "",
              "Optional prediction json path. Empty means do not dump json");
DEFINE_string(label_output_dir, "./labels",
              "Output directory for YOLO detection label txt files");
DEFINE_string(class_names_file, "", "Optional class names file, one label per line");

DEFINE_double(score_threshold, 0.20, "Detection confidence threshold");
DEFINE_double(nms_threshold, 0.50, "NMS IoU threshold");
DEFINE_int32(max_detections, 300, "Max detections after NMS");
DEFINE_int32(loop_count, 1,
             "How many rounds to iterate input images. <=0 means infinite loop");
DEFINE_int32(loop_sleep_ms, 0, "Sleep milliseconds between loop rounds");
DEFINE_int32(warmup_count, 0, "Warmup runs before formal loop (first image reused)");
DEFINE_int32(log_every, 20, "Print latency summary every N processed images");
DEFINE_bool(save_visualization, true, "Whether to save visualization images");
DEFINE_bool(save_labels, false, "Whether to save YOLO detection labels");
DEFINE_bool(draw_bbox, true, "Whether to draw bbox lines");
DEFINE_bool(draw_label, true, "Whether to draw class labels");

DEFINE_int32(
    log_level, 2,
    "Logging level (trace=0, debug=1, info=2, warn=3, err=4, critical=5, never=6)");

#define MODULE_NAME "DNN_BASIC_SAMPLE"
#define LOGD(err_msg, ...) HFLOGM_D(MODULE_NAME, err_msg, ##__VA_ARGS__)
#define LOGI(err_msg, ...) HFLOGM_I(MODULE_NAME, err_msg, ##__VA_ARGS__)
#define LOGE(err_msg, ...) HFLOGM_E(MODULE_NAME, err_msg, ##__VA_ARGS__)
#define LOGW(err_msg, ...) HFLOGM_W(MODULE_NAME, err_msg, ##__VA_ARGS__)

#define HB_CHECK_SUCCESS(value, errmsg)             \
  do {                                              \
    auto ret_code = value;                          \
    if (ret_code != 0) {                            \
      LOGE("{}, error code: {}", errmsg, ret_code); \
      return ret_code;                              \
    }                                               \
  } while (0)

#define ALIGN(value, alignment) (((value) + ((alignment)-1)) & ~((alignment)-1))
#define ALIGN_32(value) ALIGN(value, 32)

namespace {

const int kMaxDims = 8;
const int kNumAnchors = 3;
const int kNumClasses = 42;
const int kOutputChannels = kNumClasses + 5;
const int kStrideCount = 3;

const char *kDefaultClassNames[kNumClasses] = {
    "green_circle",
    "green_arrow_left",
    "green_arrow_straight",
    "green_arrow_right",
    "red_circle",
    "red_arrow_left",
    "red_arrow_straight",
    "red_arrow_right",
    "yellow_circle",
    "yellow_arrow_left",
    "yellow_arrow_straight",
    "yellow_arrow_right",
    "off",
    "unkonwn",
    "traffic_lamp",
    "parking_pole",
    "traffic_cone",
    "fence",
    "person",
    "red_pedestrian",
    "green_pedestrian",
    "red_bicycle",
    "green_bicycle",
    "pipeline",
    "Prohibition_sign",
    "cordon",
    "leaf",
    "bottle",
    "fall_person",
    "traffic_sign",
    "smoke",
    "cable",
    "confetti",
    "trash_bag",
    "shit",
    "bicycle",
    "stool",
    "manhole_cover",
    "manhole_cover_broken",
    "manhole_cover_lost",
    "manhole_cover_moved",
    "paper_ball"};

const float kAnchors[kStrideCount][kNumAnchors][2] = {
    {{10.0f, 13.0f}, {16.0f, 30.0f}, {33.0f, 23.0f}},
    {{30.0f, 61.0f}, {62.0f, 45.0f}, {59.0f, 119.0f}},
    {{116.0f, 90.0f}, {156.0f, 198.0f}, {373.0f, 326.0f}}};
const float kStrides[kStrideCount] = {8.0f, 16.0f, 32.0f};

enum HeadLayout {
  HEAD_LAYOUT_NONE = 0,
  HEAD_LAYOUT_NAHWC,
  HEAD_LAYOUT_NHWAC,
  HEAD_LAYOUT_NHWC_FLAT,
  HEAD_LAYOUT_NCHW_FLAT
};

struct Detection {
  float x1;
  float y1;
  float x2;
  float y2;
  float score;
  int cls_id;
};

struct PredictionRecord {
  std::string image_path;
  std::string image_name;
  Detection det;
};

struct LetterBoxInfo {
  float scale;
  float scale_x;
  float scale_y;
  float tx;
  float ty;
  int input_w;
  int input_h;
  int orig_w;
  int orig_h;
  LetterBoxInfo()
      : scale(1.0f),
        scale_x(1.0f),
        scale_y(1.0f),
        tx(0.0f),
        ty(0.0f),
        input_w(0),
        input_h(0),
        orig_w(0),
        orig_h(0) {}
};

struct YoloHead {
  int h;
  int w;
  std::vector<float> data;  // H * W * anchors * channels, all in float.
  YoloHead() : h(0), w(0) {}
};

struct StageLatency {
  double preprocess_ms;
  double infer_ms;
  double postprocess_ms;
  double total_ms;
  StageLatency()
      : preprocess_ms(0.0), infer_ms(0.0), postprocess_ms(0.0), total_ms(0.0) {}
};

struct LatencyAccumulator {
  int count;
  double preprocess_sum;
  double infer_sum;
  double postprocess_sum;
  double total_sum;
  double preprocess_min;
  double infer_min;
  double postprocess_min;
  double total_min;
  double preprocess_max;
  double infer_max;
  double postprocess_max;
  double total_max;
  LatencyAccumulator()
      : count(0),
        preprocess_sum(0.0),
        infer_sum(0.0),
        postprocess_sum(0.0),
        total_sum(0.0),
        preprocess_min(std::numeric_limits<double>::max()),
        infer_min(std::numeric_limits<double>::max()),
        postprocess_min(std::numeric_limits<double>::max()),
        total_min(std::numeric_limits<double>::max()),
        preprocess_max(0.0),
        infer_max(0.0),
        postprocess_max(0.0),
        total_max(0.0) {}
};

typedef std::chrono::steady_clock LatencyClock;

std::string Trim(const std::string &s) {
  size_t b = 0;
  while (b < s.size() &&
         (s[b] == ' ' || s[b] == '\t' || s[b] == '\r' || s[b] == '\n')) {
    ++b;
  }
  size_t e = s.size();
  while (e > b &&
         (s[e - 1] == ' ' || s[e - 1] == '\t' || s[e - 1] == '\r' ||
          s[e - 1] == '\n')) {
    --e;
  }
  return s.substr(b, e - b);
}

std::string ToLower(std::string s) {
  for (size_t i = 0; i < s.size(); ++i) {
    s[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(s[i])));
  }
  return s;
}

bool IsAbsolutePath(const std::string &path) {
  return !path.empty() && path[0] == '/';
}

std::string JoinPath(const std::string &dir, const std::string &name) {
  if (dir.empty()) return name;
  if (name.empty()) return dir;
  if (dir[dir.size() - 1] == '/') return dir + name;
  return dir + "/" + name;
}

std::string GetBaseName(const std::string &path) {
  size_t pos = path.find_last_of("/\\");
  if (pos == std::string::npos) return path;
  return path.substr(pos + 1);
}

std::string GetStem(const std::string &path) {
  std::string name = GetBaseName(path);
  size_t pos = name.find_last_of('.');
  if (pos == std::string::npos) return name;
  return name.substr(0, pos);
}

std::string JsonEscape(const std::string &s) {
  std::ostringstream oss;
  for (size_t i = 0; i < s.size(); ++i) {
    unsigned char ch = static_cast<unsigned char>(s[i]);
    switch (ch) {
      case '\"':
        oss << "\\\"";
        break;
      case '\\':
        oss << "\\\\";
        break;
      case '\b':
        oss << "\\b";
        break;
      case '\f':
        oss << "\\f";
        break;
      case '\n':
        oss << "\\n";
        break;
      case '\r':
        oss << "\\r";
        break;
      case '\t':
        oss << "\\t";
        break;
      default:
        if (ch < 0x20) {
          oss << "\\u" << std::hex << std::setw(4) << std::setfill('0')
              << static_cast<int>(ch) << std::dec << std::setfill(' ');
        } else {
          oss << static_cast<char>(ch);
        }
        break;
    }
  }
  return oss.str();
}

bool EndsWithImageExt(const std::string &name) {
  std::string low = ToLower(name);
  return low.size() >= 4 &&
         (low.rfind(".jpg") == low.size() - 4 ||
          low.rfind(".png") == low.size() - 4 ||
          low.rfind(".bmp") == low.size() - 4 ||
          (low.size() >= 5 && low.rfind(".jpeg") == low.size() - 5) ||
          (low.size() >= 5 && low.rfind(".webp") == low.size() - 5));
}

bool IsRegularFile(const std::string &path) {
  struct stat st;
  if (stat(path.c_str(), &st) != 0) return false;
  return S_ISREG(st.st_mode);
}

int EnsureDirExists(const std::string &dir) {
  if (dir.empty()) return 0;
  if (access(dir.c_str(), F_OK) == 0) return 0;

  std::string path;
  path.reserve(dir.size() + 1);
  if (!dir.empty() && dir[0] == '/') {
    path = "/";
  }

  size_t start = (dir.size() > 0 && dir[0] == '/') ? 1 : 0;
  while (start <= dir.size()) {
    size_t pos = dir.find('/', start);
    std::string part =
        (pos == std::string::npos) ? dir.substr(start) : dir.substr(start, pos - start);
    if (!part.empty()) {
      if (!path.empty() && path[path.size() - 1] != '/') path += "/";
      path += part;
      if (access(path.c_str(), F_OK) != 0) {
        if (mkdir(path.c_str(), 0755) != 0) {
          LOGE("mkdir failed: {}", path);
          return -1;
        }
      }
    }
    if (pos == std::string::npos) break;
    start = pos + 1;
  }
  return 0;
}

int CollectImages(const std::string &image_dir, std::vector<std::string> &images) {
  images.clear();
  DIR *dir = opendir(image_dir.c_str());
  if (dir == NULL) {
    LOGE("open image_dir failed: {}", image_dir);
    return -1;
  }

  struct dirent *entry = NULL;
  while ((entry = readdir(dir)) != NULL) {
    std::string name = entry->d_name;
    if (name == "." || name == "..") continue;
    if (!EndsWithImageExt(name)) continue;
    std::string full = JoinPath(image_dir, name);
    if (!IsRegularFile(full)) continue;
    images.push_back(full);
  }
  closedir(dir);
  std::sort(images.begin(), images.end());
  return 0;
}

double DurationMs(const LatencyClock::time_point &start,
                  const LatencyClock::time_point &end) {
  return std::chrono::duration<double, std::milli>(end - start).count();
}

void AddLatency(LatencyAccumulator &acc, const StageLatency &lat) {
  ++acc.count;
  acc.preprocess_sum += lat.preprocess_ms;
  acc.infer_sum += lat.infer_ms;
  acc.postprocess_sum += lat.postprocess_ms;
  acc.total_sum += lat.total_ms;

  acc.preprocess_min = std::min(acc.preprocess_min, lat.preprocess_ms);
  acc.infer_min = std::min(acc.infer_min, lat.infer_ms);
  acc.postprocess_min = std::min(acc.postprocess_min, lat.postprocess_ms);
  acc.total_min = std::min(acc.total_min, lat.total_ms);

  acc.preprocess_max = std::max(acc.preprocess_max, lat.preprocess_ms);
  acc.infer_max = std::max(acc.infer_max, lat.infer_ms);
  acc.postprocess_max = std::max(acc.postprocess_max, lat.postprocess_ms);
  acc.total_max = std::max(acc.total_max, lat.total_ms);
}

void LogLatencySummary(const std::string &prefix, const LatencyAccumulator &acc) {
  if (acc.count <= 0) return;
  const double inv = 1.0 / static_cast<double>(acc.count);
  LOGI("{} latency(ms) avg: preprocess={:.3f}, infer={:.3f}, postprocess={:.3f}, "
       "total={:.3f}",
       prefix, acc.preprocess_sum * inv, acc.infer_sum * inv,
       acc.postprocess_sum * inv, acc.total_sum * inv);
  LOGI("{} latency(ms) min: preprocess={:.3f}, infer={:.3f}, postprocess={:.3f}, "
       "total={:.3f}",
       prefix, acc.preprocess_min, acc.infer_min, acc.postprocess_min, acc.total_min);
  LOGI("{} latency(ms) max: preprocess={:.3f}, infer={:.3f}, postprocess={:.3f}, "
       "total={:.3f}",
       prefix, acc.preprocess_max, acc.infer_max, acc.postprocess_max, acc.total_max);
}

float Sigmoid(float x) {
  if (x >= 0.0f) {
    float z = std::exp(-x);
    return 1.0f / (1.0f + z);
  }
  float z = std::exp(x);
  return z / (1.0f + z);
}

float ClipFloat(float v, float lo, float hi) {
  if (v < lo) return lo;
  if (v > hi) return hi;
  return v;
}

float ComputeIoU(const Detection &a, const Detection &b) {
  float xx1 = std::max(a.x1, b.x1);
  float yy1 = std::max(a.y1, b.y1);
  float xx2 = std::min(a.x2, b.x2);
  float yy2 = std::min(a.y2, b.y2);
  float w = std::max(0.0f, xx2 - xx1);
  float h = std::max(0.0f, yy2 - yy1);
  float inter = w * h;
  float area_a = std::max(0.0f, a.x2 - a.x1) * std::max(0.0f, a.y2 - a.y1);
  float area_b = std::max(0.0f, b.x2 - b.x1) * std::max(0.0f, b.y2 - b.y1);
  float uni = area_a + area_b - inter;
  if (uni <= 1e-6f) return 0.0f;
  return inter / uni;
}

std::vector<Detection> ClassAwareNms(const std::vector<Detection> &dets,
                                     float iou_thr, int max_det) {
  std::vector<Detection> sorted = dets;
  std::sort(sorted.begin(), sorted.end(),
            [](const Detection &a, const Detection &b) {
              return a.score > b.score;
            });

  std::vector<Detection> kept;
  kept.reserve(sorted.size());
  for (size_t i = 0; i < sorted.size(); ++i) {
    const Detection &cand = sorted[i];
    bool keep = true;
    for (size_t j = 0; j < kept.size(); ++j) {
      const Detection &sel = kept[j];
      if (sel.cls_id != cand.cls_id) continue;
      if (ComputeIoU(cand, sel) > iou_thr) {
        keep = false;
        break;
      }
    }
    if (keep) {
      kept.push_back(cand);
      if (max_det > 0 && static_cast<int>(kept.size()) >= max_det) break;
    }
  }
  return kept;
}

int GetTensorTypeBytes(int tensor_type) {
  switch (tensor_type) {
    case HB_DNN_TENSOR_TYPE_F32:
    case HB_DNN_TENSOR_TYPE_S32:
    case HB_DNN_TENSOR_TYPE_U32:
      return 4;
    case HB_DNN_TENSOR_TYPE_S16:
    case HB_DNN_TENSOR_TYPE_U16:
      return 2;
    case HB_DNN_TENSOR_TYPE_S8:
    case HB_DNN_TENSOR_TYPE_U8:
      return 1;
    default:
      return 4;
  }
}

float ReadRawValueAsFloat(const hbDNNTensorProperties &prop, const uint8_t *ptr) {
  switch (prop.tensorType) {
    case HB_DNN_TENSOR_TYPE_F32:
      return *reinterpret_cast<const float *>(ptr);
    case HB_DNN_TENSOR_TYPE_S32:
      return static_cast<float>(*reinterpret_cast<const int32_t *>(ptr));
    case HB_DNN_TENSOR_TYPE_U32:
      return static_cast<float>(*reinterpret_cast<const uint32_t *>(ptr));
    case HB_DNN_TENSOR_TYPE_S16:
      return static_cast<float>(*reinterpret_cast<const int16_t *>(ptr));
    case HB_DNN_TENSOR_TYPE_U16:
      return static_cast<float>(*reinterpret_cast<const uint16_t *>(ptr));
    case HB_DNN_TENSOR_TYPE_S8:
      return static_cast<float>(*reinterpret_cast<const int8_t *>(ptr));
    case HB_DNN_TENSOR_TYPE_U8:
      return static_cast<float>(*reinterpret_cast<const uint8_t *>(ptr));
    default:
      return static_cast<float>(*reinterpret_cast<const int32_t *>(ptr));
  }
}

float DequantizeIfNeeded(const hbDNNTensorProperties &prop, float raw_value,
                         const int *indices, int ndims) {
  if (prop.quantiType != hbDNNQuantiType::SCALE) return raw_value;
  const auto &scale_info = prop.scale;
  if (scale_info.scaleData == NULL || scale_info.scaleLen <= 0) {
    return raw_value;
  }
  int sid = 0;
  if (prop.quantizeAxis != INT32_MIN && prop.quantizeAxis >= 0 &&
      prop.quantizeAxis < ndims && scale_info.scaleLen > 1) {
    sid = indices[prop.quantizeAxis];
    if (sid < 0) sid = 0;
    if (sid >= scale_info.scaleLen) sid = scale_info.scaleLen - 1;
  }
  float scale = scale_info.scaleData[sid];
  int32_t zp = 0;
  if (scale_info.zeroPointData != NULL && scale_info.zeroPointLen > 0) {
    int zid = sid;
    if (zid >= scale_info.zeroPointLen) zid = scale_info.zeroPointLen - 1;
    if (zid < 0) zid = 0;
    zp = scale_info.zeroPointData[zid];
  }
  return (raw_value - static_cast<float>(zp)) * scale;
}

void ResolveCompactStrides(const hbDNNTensorProperties &prop, int dims[kMaxDims],
                           int stride[kMaxDims], int ndims) {
  int elem_bytes = GetTensorTypeBytes(prop.tensorType);
  for (int i = 0; i < ndims; ++i) {
    dims[i] = prop.validShape.dimensionSize[i];
    stride[i] = prop.stride[i];
  }
  if (ndims <= 0) return;
  if (stride[ndims - 1] <= 0) stride[ndims - 1] = elem_bytes;
  for (int i = ndims - 2; i >= 0; --i) {
    if (stride[i] <= 0) {
      stride[i] = stride[i + 1] * dims[i + 1];
    }
  }
}

int LoadClassNames(const std::string &file_path, std::vector<std::string> &names) {
  names.clear();
  for (int i = 0; i < kNumClasses; ++i) {
    names.push_back(kDefaultClassNames[i]);
  }
  if (file_path.empty()) return 0;

  std::ifstream ifs(file_path.c_str());
  if (!ifs.is_open()) {
    LOGW("class names file open failed: {}, use built-in YOLOv7 names", file_path);
    return -1;
  }
  std::vector<std::string> loaded;
  std::string line;
  while (std::getline(ifs, line)) {
    line = Trim(line);
    if (!line.empty()) loaded.push_back(line);
  }
  if (!loaded.empty()) {
    names = loaded;
    LOGI("loaded {} class names from {}", names.size(), file_path);
  }
  return 0;
}

void DrawDetections(cv::Mat &image, const std::vector<Detection> &dets,
                    const std::vector<std::string> &class_names) {
  if (!FLAGS_draw_bbox && !FLAGS_draw_label) return;
  for (size_t i = 0; i < dets.size(); ++i) {
    const Detection &d = dets[i];
    int cls = d.cls_id;
    cv::Scalar color((cls * 37) % 255, (cls * 17 + 60) % 255,
                     (cls * 29 + 120) % 255);
    cv::Point p1(static_cast<int>(std::round(d.x1)),
                 static_cast<int>(std::round(d.y1)));
    cv::Point p2(static_cast<int>(std::round(d.x2)),
                 static_cast<int>(std::round(d.y2)));
    if (FLAGS_draw_bbox) {
      cv::rectangle(image, p1, p2, color, 2);
    }

    if (!FLAGS_draw_label) continue;
    std::ostringstream oss;
    std::string cls_name =
        (cls >= 0 && cls < static_cast<int>(class_names.size()))
            ? class_names[cls]
            : std::to_string(cls);
    oss << cls_name << " " << std::fixed << std::setprecision(2) << d.score;
    int base_line = 0;
    cv::Size text_size =
        cv::getTextSize(oss.str(), cv::FONT_HERSHEY_SIMPLEX, 0.5, 1, &base_line);
    int x = std::max(0, p1.x);
    int y = std::max(text_size.height + 2, p1.y);
    cv::rectangle(image, cv::Point(x, y - text_size.height - 4),
                  cv::Point(x + text_size.width + 4, y + base_line - 4), color, -1);
    cv::putText(image, oss.str(), cv::Point(x + 2, y - 4),
                cv::FONT_HERSHEY_SIMPLEX, 0.5, cv::Scalar(0, 0, 0), 1);
  }
}

int WriteYoloLabels(const std::string &label_path,
                    const std::vector<Detection> &dets, int image_w,
                    int image_h) {
  if (image_w <= 0 || image_h <= 0) {
    LOGE("invalid image size for label export: {}x{}", image_w, image_h);
    return -1;
  }
  std::ofstream ofs(label_path.c_str());
  if (!ofs.is_open()) {
    LOGE("open label file failed: {}", label_path);
    return -1;
  }
  for (size_t i = 0; i < dets.size(); ++i) {
    const Detection &d = dets[i];
    float bw = std::max(0.0f, d.x2 - d.x1);
    float bh = std::max(0.0f, d.y2 - d.y1);
    float cx = d.x1 + bw * 0.5f;
    float cy = d.y1 + bh * 0.5f;
    ofs << d.cls_id << " " << std::fixed << std::setprecision(8)
        << ClipFloat(cx / static_cast<float>(image_w), 0.0f, 1.0f) << " "
        << ClipFloat(cy / static_cast<float>(image_h), 0.0f, 1.0f) << " "
        << ClipFloat(bw / static_cast<float>(image_w), 0.0f, 1.0f) << " "
        << ClipFloat(bh / static_cast<float>(image_h), 0.0f, 1.0f) << " "
        << d.score << "\n";
  }
  ofs.close();
  return 0;
}

int WritePredictionJson(const std::string &json_path,
                        const std::vector<PredictionRecord> &records) {
  if (json_path.empty()) return 0;
  std::ofstream ofs(json_path.c_str());
  if (!ofs.is_open()) {
    LOGE("open output json failed: {}", json_path);
    return -1;
  }
  ofs << "[\n";
  for (size_t i = 0; i < records.size(); ++i) {
    const PredictionRecord &r = records[i];
    const Detection &d = r.det;
    ofs << "  {\"image_path\":\"" << JsonEscape(r.image_path)
        << "\",\"image_name\":\"" << JsonEscape(r.image_name)
        << "\",\"bbox\":[" << std::fixed << std::setprecision(6) << d.x1 << ","
        << d.y1 << "," << d.x2 << "," << d.y2 << "],\"score\":" << d.score
        << ",\"class_id\":" << d.cls_id << "}";
    if (i + 1 < records.size()) ofs << ",";
    ofs << "\n";
  }
  ofs << "]\n";
  ofs.close();
  LOGI("prediction json saved: {}, records={}", json_path, records.size());
  return 0;
}

int ConvertBgrToNv12(const cv::Mat &bgr_image, std::vector<uint8_t> &nv12,
                     int &nv12_width, int &nv12_height) {
  if (bgr_image.empty()) {
    LOGE("input image is empty");
    return -1;
  }

  cv::Mat even_bgr_image;
  nv12_width = bgr_image.cols + (bgr_image.cols % 2);
  nv12_height = bgr_image.rows + (bgr_image.rows % 2);
  if (nv12_width != bgr_image.cols || nv12_height != bgr_image.rows) {
    cv::copyMakeBorder(bgr_image, even_bgr_image, 0,
                       nv12_height - bgr_image.rows, 0,
                       nv12_width - bgr_image.cols, cv::BORDER_REPLICATE);
  } else {
    even_bgr_image = bgr_image;
  }

  cv::Mat yuv_i420;
  cv::cvtColor(even_bgr_image, yuv_i420, cv::COLOR_BGR2YUV_I420);

  const int y_size = nv12_width * nv12_height;
  const int uv_size = y_size / 4;
  nv12.resize(static_cast<size_t>(y_size * 3 / 2));
  memcpy(nv12.data(), yuv_i420.data, static_cast<size_t>(y_size));

  const uint8_t *u_src = yuv_i420.data + y_size;
  const uint8_t *v_src = u_src + uv_size;
  uint8_t *uv_dst = nv12.data() + y_size;
  for (int i = 0; i < uv_size; ++i) {
    uv_dst[2 * i] = u_src[i];
    uv_dst[2 * i + 1] = v_src[i];
  }
  return 0;
}

int ReadNv12File(const std::string &file_path, int width, int height,
                 std::vector<uint8_t> &nv12) {
  if (file_path.empty() || width <= 0 || height <= 0 ||
      (width % 2) != 0 || (height % 2) != 0) {
    LOGE("invalid NV12 input: file={}, width={}, height={}", file_path, width,
         height);
    return -1;
  }

  const size_t expected_size =
      static_cast<size_t>(width) * static_cast<size_t>(height) * 3 / 2;
  nv12.resize(expected_size);

  std::ifstream ifs(file_path.c_str(), std::ios::binary);
  if (!ifs.is_open()) {
    LOGE("open NV12 file failed: {}", file_path);
    return -1;
  }
  ifs.read(reinterpret_cast<char *>(nv12.data()),
           static_cast<std::streamsize>(expected_size));
  const std::streamsize read_size = ifs.gcount();
  if (read_size != static_cast<std::streamsize>(expected_size)) {
    LOGE("NV12 file size mismatch: {}, expected {} bytes, read {} bytes",
         file_path, expected_size, static_cast<long long>(read_size));
    return -1;
  }
  return 0;
}

int FindRoiResizeFriendlySourceSize(int width, int height, int dst_width,
                                    int dst_height, int &src_width,
                                    int &src_height) {
  if (width <= 0 || height <= 0 || dst_width <= 0 || dst_height <= 0) {
    return -1;
  }

  uint64_t best_cost = std::numeric_limits<uint64_t>::max();
  int best_extra = std::numeric_limits<int>::max();
  src_width = width;
  src_height = height;

  for (int extra_w = 0; extra_w <= 64; extra_w += 2) {
    for (int extra_h = 0; extra_h <= 64; extra_h += 2) {
      const int candidate_w = width + extra_w;
      const int candidate_h = height + extra_h;
      const float scale =
          std::min(static_cast<float>(dst_width) /
                       static_cast<float>(candidate_w),
                   static_cast<float>(dst_height) /
                       static_cast<float>(candidate_h));
      if (scale < (1.0f / 32.0f) || scale > 32.0f) {
        continue;
      }

      const int resized_w =
          static_cast<int>(std::round(static_cast<float>(candidate_w) * scale));
      const int resized_h =
          static_cast<int>(std::round(static_cast<float>(candidate_h) * scale));
      const int pad_w = dst_width - resized_w;
      const int pad_h = dst_height - resized_h;
      if (pad_w < 0 || pad_h < 0 || (pad_w % 4) != 0 ||
          (pad_h % 4) != 0) {
        continue;
      }

      const uint64_t cost =
          static_cast<uint64_t>(extra_w) * static_cast<uint64_t>(candidate_h) +
          static_cast<uint64_t>(extra_h) * static_cast<uint64_t>(candidate_w);
      const int extra = extra_w + extra_h;
      if (cost < best_cost || (cost == best_cost && extra < best_extra)) {
        best_cost = cost;
        best_extra = extra;
        src_width = candidate_w;
        src_height = candidate_h;
      }
    }
  }

  return best_cost == std::numeric_limits<uint64_t>::max() ? -1 : 0;
}

class YoloV7Runner {
 public:
  YoloV7Runner()
      : packed_dnn_handle_(NULL),
        dnn_handle_(NULL),
        input_count_(0),
        output_count_(0),
        input_h_(0),
        input_w_(0),
        vp_src_mem_{0, NULL, 0},
        vp_src_w_(0),
        vp_src_h_(0),
        vp_src_stride_(0),
        initialized_(false) {}

  ~YoloV7Runner() { Release(); }

  int Init(const std::string &model_file) {
    if (model_file.empty()) {
      LOGE("model file is empty");
      return -1;
    }
    const char *model_path = model_file.c_str();
    const char **model_name_list = NULL;
    int model_count = 0;

    HB_CHECK_SUCCESS(
        hbDNNInitializeFromFiles(&packed_dnn_handle_, &model_path, 1),
        "hbDNNInitializeFromFiles failed");
    HB_CHECK_SUCCESS(hbDNNGetModelNameList(&model_name_list, &model_count,
                                           packed_dnn_handle_),
                     "hbDNNGetModelNameList failed");
    HB_CHECK_SUCCESS(
        hbDNNGetModelHandle(&dnn_handle_, packed_dnn_handle_, model_name_list[0]),
        "hbDNNGetModelHandle failed");
    HB_CHECK_SUCCESS(PrepareTensors(), "PrepareTensors failed");

    if (input_count_ < 2) {
      LOGE("YOLOv7 NV12 model expects Y and UV input tensors, got {}",
           input_count_);
      return -1;
    }
    input_h_ = input_tensors_[0].properties.validShape.dimensionSize[1];
    input_w_ = input_tensors_[0].properties.validShape.dimensionSize[2];
    if (input_h_ <= 0 || input_w_ <= 0) {
      LOGE("invalid input shape: h={}, w={}", input_h_, input_w_);
      return -1;
    }
    if (output_count_ != 3) {
      LOGW("YOLOv7 usually has 3 output heads, current model outputs: {}",
           output_count_);
    }
    initialized_ = true;
    LOGI("yolov7 init success, model input: {}x{}, outputs: {}", input_w_, input_h_,
         output_count_);
    return 0;
  }

  int Infer(const cv::Mat &bgr_image, std::vector<Detection> &detections,
            StageLatency *latency = NULL) {
    detections.clear();
    if (!initialized_) {
      LOGE("runner not initialized");
      return -1;
    }
    const LatencyClock::time_point t0 = LatencyClock::now();
    LetterBoxInfo lb_info;
    const LatencyClock::time_point t_pre_start = LatencyClock::now();
    std::vector<uint8_t> nv12;
    int nv12_width = 0;
    int nv12_height = 0;
    HB_CHECK_SUCCESS(ConvertBgrToNv12(bgr_image, nv12, nv12_width, nv12_height),
                     "ConvertBgrToNv12 failed");
    const int y_size = nv12_width * nv12_height;
    HB_CHECK_SUCCESS(PrepareInputData(nv12.data(), nv12.data() + y_size,
                                      nv12_width, nv12_height, nv12_width,
                                      nv12_width, lb_info),
                     "PrepareInputData failed");
    const LatencyClock::time_point t_pre_end = LatencyClock::now();

    const LatencyClock::time_point t_infer_start = LatencyClock::now();
    HB_CHECK_SUCCESS(RunTask(), "RunTask failed");
    const LatencyClock::time_point t_infer_end = LatencyClock::now();

    const LatencyClock::time_point t_post_start = LatencyClock::now();
    HB_CHECK_SUCCESS(DecodeOutputs(lb_info, detections), "DecodeOutputs failed");
    const LatencyClock::time_point t_post_end = LatencyClock::now();

    if (latency != NULL) {
      latency->preprocess_ms = DurationMs(t_pre_start, t_pre_end);
      latency->infer_ms = DurationMs(t_infer_start, t_infer_end);
      latency->postprocess_ms = DurationMs(t_post_start, t_post_end);
      latency->total_ms = DurationMs(t0, t_post_end);
    }
    return 0;
  }

  int InferNv12(const uint8_t *y_data, const uint8_t *uv_data, int width,
                int height, int y_stride, int uv_stride,
                std::vector<Detection> &detections,
                StageLatency *latency = NULL) {
    detections.clear();
    if (!initialized_) {
      LOGE("runner not initialized");
      return -1;
    }
    const LatencyClock::time_point t0 = LatencyClock::now();
    LetterBoxInfo lb_info;
    const LatencyClock::time_point t_pre_start = LatencyClock::now();
    HB_CHECK_SUCCESS(PrepareInputData(y_data, uv_data, width, height, y_stride,
                                      uv_stride, lb_info),
                     "PrepareInputData failed");
    const LatencyClock::time_point t_pre_end = LatencyClock::now();

    const LatencyClock::time_point t_infer_start = LatencyClock::now();
    HB_CHECK_SUCCESS(RunTask(), "RunTask failed");
    const LatencyClock::time_point t_infer_end = LatencyClock::now();

    const LatencyClock::time_point t_post_start = LatencyClock::now();
    HB_CHECK_SUCCESS(DecodeOutputs(lb_info, detections), "DecodeOutputs failed");
    const LatencyClock::time_point t_post_end = LatencyClock::now();

    if (latency != NULL) {
      latency->preprocess_ms = DurationMs(t_pre_start, t_pre_end);
      latency->infer_ms = DurationMs(t_infer_start, t_infer_end);
      latency->postprocess_ms = DurationMs(t_post_start, t_post_end);
      latency->total_ms = DurationMs(t0, t_post_end);
    }
    return 0;
  }

 private:
  int PrepareTensors() {
    HB_CHECK_SUCCESS(hbDNNGetInputCount(&input_count_, dnn_handle_),
                     "hbDNNGetInputCount failed");
    HB_CHECK_SUCCESS(hbDNNGetOutputCount(&output_count_, dnn_handle_),
                     "hbDNNGetOutputCount failed");
    input_tensors_.resize(input_count_);
    output_tensors_.resize(output_count_);

    for (int i = 0; i < input_count_; ++i) {
      HB_CHECK_SUCCESS(
          hbDNNGetInputTensorProperties(&input_tensors_[i].properties, dnn_handle_, i),
          "hbDNNGetInputTensorProperties failed");

      int ndims = input_tensors_[i].properties.validShape.numDimensions;
      for (int d = ndims - 1; d >= 0; --d) {
        if (input_tensors_[i].properties.stride[d] == -1 && d + 1 < ndims) {
          int cur_stride =
              input_tensors_[i].properties.stride[d + 1] *
              input_tensors_[i].properties.validShape.dimensionSize[d + 1];
          input_tensors_[i].properties.stride[d] = ALIGN_32(cur_stride);
        }
      }
      int mem_size = 0;
      if (ndims > 0 && input_tensors_[i].properties.stride[0] > 0) {
        mem_size = input_tensors_[i].properties.stride[0] *
                   input_tensors_[i].properties.validShape.dimensionSize[0];
      }
      if (mem_size <= 0) {
        mem_size = input_tensors_[i].properties.alignedByteSize;
      }
      HB_CHECK_SUCCESS(hbUCPMallocCached(&input_tensors_[i].sysMem, mem_size, 0),
                       "hbUCPMallocCached input failed");
      memset(input_tensors_[i].sysMem.virAddr, 0, static_cast<size_t>(mem_size));
    }

    for (int i = 0; i < output_count_; ++i) {
      HB_CHECK_SUCCESS(hbDNNGetOutputTensorProperties(&output_tensors_[i].properties,
                                                      dnn_handle_, i),
                       "hbDNNGetOutputTensorProperties failed");
      int mem_size = output_tensors_[i].properties.alignedByteSize;
      HB_CHECK_SUCCESS(hbUCPMallocCached(&output_tensors_[i].sysMem, mem_size, 0),
                       "hbUCPMallocCached output failed");
      memset(output_tensors_[i].sysMem.virAddr, 0, static_cast<size_t>(mem_size));

      const char *output_name = NULL;
      if (hbDNNGetOutputName(&output_name, dnn_handle_, i) == 0) {
        const hbDNNTensorProperties &prop = output_tensors_[i].properties;
        std::ostringstream shape;
        shape << "[";
        for (int d = 0; d < prop.validShape.numDimensions; ++d) {
          if (d > 0) shape << ",";
          shape << prop.validShape.dimensionSize[d];
        }
        shape << "]";
        LOGI("output[{}] name={}, shape={}", i, output_name, shape.str());
      }
    }
    return 0;
  }

  int EnsureVpSourceBuffer(int width, int height) {
    const int stride = width;
    const uint64_t mem_size =
        static_cast<uint64_t>(stride) * static_cast<uint64_t>(height) * 3 / 2;
    if (vp_src_mem_.virAddr != NULL && vp_src_w_ == width &&
        vp_src_h_ == height && vp_src_stride_ == stride &&
        vp_src_mem_.memSize >= mem_size) {
      return 0;
    }

    if (vp_src_mem_.virAddr != NULL) {
      hbUCPFree(&vp_src_mem_);
      vp_src_mem_.virAddr = NULL;
      vp_src_mem_.phyAddr = 0;
      vp_src_mem_.memSize = 0;
    }
    HB_CHECK_SUCCESS(hbUCPMallocCached(&vp_src_mem_, mem_size, 0),
                     "hbUCPMallocCached VP source failed");
    vp_src_w_ = width;
    vp_src_h_ = height;
    vp_src_stride_ = stride;
    return 0;
  }

  int CopyNv12ToVpSource(const uint8_t *y_data, const uint8_t *uv_data,
                         int width, int height, int y_stride, int uv_stride,
                         int src_width, int src_height) {
    if (src_width < width || src_height < height || (src_width % 2) != 0 ||
        (src_height % 2) != 0) {
      LOGE("invalid VP source canvas: input={}x{}, canvas={}x{}", width, height,
           src_width, src_height);
      return -1;
    }

    HB_CHECK_SUCCESS(EnsureVpSourceBuffer(src_width, src_height),
                     "EnsureVpSourceBuffer failed");
    uint8_t *dst_y = reinterpret_cast<uint8_t *>(vp_src_mem_.virAddr);
    uint8_t *dst_uv = dst_y + vp_src_stride_ * src_height;
    memset(dst_y, 114, static_cast<size_t>(vp_src_stride_) * src_height);
    memset(dst_uv, 128,
           static_cast<size_t>(vp_src_stride_) * src_height / 2);
    for (int h = 0; h < height; ++h) {
      memcpy(dst_y + h * vp_src_stride_, y_data + h * y_stride,
             static_cast<size_t>(width));
    }
    for (int h = 0; h < height / 2; ++h) {
      memcpy(dst_uv + h * vp_src_stride_, uv_data + h * uv_stride,
             static_cast<size_t>(width));
    }
    hbUCPMemFlush(&vp_src_mem_, HB_SYS_MEM_CACHE_CLEAN);
    return 0;
  }

  int RunVpTask(hbUCPTaskHandle_t task_handle) {
    if (task_handle == NULL) {
      LOGE("VP task handle is null");
      return -1;
    }
    hbUCPSchedParam sched_param;
    HB_UCP_INITIALIZE_SCHED_PARAM(&sched_param);
    sched_param.backend = HB_UCP_DSP_CORE_0;

    int ret = hbUCPSubmitTask(task_handle, &sched_param);
    if (ret != 0) {
      LOGE("hbUCPSubmitTask for VP failed, error code: {}", ret);
      hbUCPReleaseTask(task_handle);
      return ret;
    }
    ret = hbUCPWaitTaskDone(task_handle, 0);
    if (ret != 0) {
      LOGE("hbUCPWaitTaskDone for VP failed, error code: {}", ret);
      hbUCPReleaseTask(task_handle);
      return ret;
    }
    HB_CHECK_SUCCESS(hbUCPReleaseTask(task_handle),
                     "hbUCPReleaseTask for VP failed");
    return 0;
  }

  int PrepareInputData(const uint8_t *y_data, const uint8_t *uv_data, int width,
                       int height, int y_stride, int uv_stride,
                       LetterBoxInfo &lb_info) {
    if (y_data == NULL || uv_data == NULL || width <= 0 || height <= 0 ||
        y_stride < width || uv_stride < width || (width % 2) != 0 ||
        (height % 2) != 0) {
      LOGE("invalid NV12 input: y={}, uv={}, size={}x{}, stride=({}, {})",
           static_cast<const void *>(y_data), static_cast<const void *>(uv_data),
           width, height, y_stride, uv_stride);
      return -1;
    }
    if (input_h_ % 2 != 0 || input_w_ % 2 != 0) {
      LOGE("model input size must be even for NV12, got {}x{}", input_w_,
           input_h_);
      return -1;
    }

    lb_info.orig_h = height;
    lb_info.orig_w = width;
    lb_info.input_h = input_h_;
    lb_info.input_w = input_w_;
    int vp_src_width = width;
    int vp_src_height = height;
    HB_CHECK_SUCCESS(FindRoiResizeFriendlySourceSize(
                         width, height, input_w_, input_h_, vp_src_width,
                         vp_src_height),
                     "FindRoiResizeFriendlySourceSize failed");

    const float scale =
        std::min(static_cast<float>(input_w_) / static_cast<float>(vp_src_width),
                 static_cast<float>(input_h_) /
                     static_cast<float>(vp_src_height));
    if (scale < (1.0f / 32.0f) || scale > 32.0f) {
      LOGE("RoiResize scale out of range [1/32, 32]: input={}x{}, dst={}x{}, "
           "scale={}",
           vp_src_width, vp_src_height, input_w_, input_h_, scale);
      return -1;
    }

    lb_info.scale = scale;
    lb_info.scale_x = scale;
    lb_info.scale_y = scale;
    lb_info.tx = (static_cast<float>(input_w_) -
                  static_cast<float>(vp_src_width) * scale) *
                 0.5f;
    lb_info.ty =
        (static_cast<float>(input_h_) -
         static_cast<float>(vp_src_height) * scale) *
        0.5f;

    HB_CHECK_SUCCESS(CopyNv12ToVpSource(y_data, uv_data, width, height,
                                        y_stride, uv_stride, vp_src_width,
                                        vp_src_height),
                     "CopyNv12ToVpSource failed");

    uint8_t *src_y = reinterpret_cast<uint8_t *>(vp_src_mem_.virAddr);
    uint8_t *src_uv = src_y + vp_src_stride_ * vp_src_height;
    hbVPImage src_img{HB_VP_IMAGE_FORMAT_NV12,
                      HB_VP_IMAGE_TYPE_U8C1,
                      vp_src_width,
                      vp_src_height,
                      vp_src_stride_,
                      src_y,
                      vp_src_mem_.phyAddr,
                      src_uv,
                      vp_src_mem_.phyAddr + vp_src_stride_ * vp_src_height,
                      vp_src_stride_};

    const int y_out_stride = input_tensors_[0].properties.stride[1];
    const int uv_out_stride = input_tensors_[1].properties.stride[1];
    uint8_t *dst_y_base =
        reinterpret_cast<uint8_t *>(input_tensors_[0].sysMem.virAddr);
    uint8_t *dst_uv_base =
        reinterpret_cast<uint8_t *>(input_tensors_[1].sysMem.virAddr);

    hbUCPMemFlush(&input_tensors_[0].sysMem, HB_SYS_MEM_CACHE_INVALIDATE);
    hbUCPMemFlush(&input_tensors_[1].sysMem, HB_SYS_MEM_CACHE_INVALIDATE);

    hbVPImage dst_img{HB_VP_IMAGE_FORMAT_NV12,
                      HB_VP_IMAGE_TYPE_U8C1,
                      input_w_,
                      input_h_,
                      y_out_stride,
                      dst_y_base,
                      input_tensors_[0].sysMem.phyAddr,
                      dst_uv_base,
                      input_tensors_[1].sysMem.phyAddr,
                      uv_out_stride};

    hbVPRoi roi{0, 0, vp_src_width - 1, vp_src_height - 1};
    hbVPRoiResizeParam roi_resize_param{HB_VP_INTER_LINEAR, {114, 128, 128, 0}};
    hbUCPTaskHandle_t vp_task_handle = NULL;
    HB_CHECK_SUCCESS(hbVPRoiResize(&vp_task_handle, &dst_img, &src_img, &roi,
                                   &roi_resize_param),
                     "hbVPRoiResize failed");
    HB_CHECK_SUCCESS(RunVpTask(vp_task_handle), "RunVpTask failed");

    hbUCPMemFlush(&input_tensors_[0].sysMem, HB_SYS_MEM_CACHE_INVALIDATE);
    hbUCPMemFlush(&input_tensors_[1].sysMem, HB_SYS_MEM_CACHE_INVALIDATE);
    return 0;
  }

  int RunTask() {
    hbUCPTaskHandle_t task_handle = NULL;
    HB_CHECK_SUCCESS(
        hbDNNInferV2(&task_handle, output_tensors_.data(), input_tensors_.data(),
                     dnn_handle_),
        "hbDNNInferV2 failed");

    hbUCPSchedParam ctrl_param;
    HB_UCP_INITIALIZE_SCHED_PARAM(&ctrl_param);
    ctrl_param.backend = HB_UCP_BPU_CORE_ANY;
    int ret = hbUCPSubmitTask(task_handle, &ctrl_param);
    if (ret != 0) {
      LOGE("hbUCPSubmitTask failed, error code: {}", ret);
      hbUCPReleaseTask(task_handle);
      return ret;
    }
    ret = hbUCPWaitTaskDone(task_handle, 0);
    if (ret != 0) {
      LOGE("hbUCPWaitTaskDone failed, error code: {}", ret);
      hbUCPReleaseTask(task_handle);
      return ret;
    }
    HB_CHECK_SUCCESS(hbUCPReleaseTask(task_handle), "hbUCPReleaseTask failed");

    for (int i = 0; i < output_count_; ++i) {
      hbUCPMemFlush(&output_tensors_[i].sysMem, HB_SYS_MEM_CACHE_INVALIDATE);
    }
    return 0;
  }

  bool ExtractHeadData(const hbDNNTensor &tensor, YoloHead &head) {
    const hbDNNTensorProperties &prop = tensor.properties;
    int ndims = prop.validShape.numDimensions;
    if (ndims < 4 || ndims > 5 || ndims > kMaxDims) return false;

    int dims[kMaxDims] = {0};
    int stride[kMaxDims] = {0};
    ResolveCompactStrides(prop, dims, stride, ndims);

    HeadLayout layout = HEAD_LAYOUT_NONE;
    int h = 0;
    int w = 0;
    if (ndims == 5) {
      if (dims[1] == kNumAnchors && dims[4] == kOutputChannels) {
        layout = HEAD_LAYOUT_NAHWC;
        h = dims[2];
        w = dims[3];
      } else if (dims[3] == kNumAnchors && dims[4] == kOutputChannels) {
        layout = HEAD_LAYOUT_NHWAC;
        h = dims[1];
        w = dims[2];
      }
    } else if (ndims == 4) {
      if (dims[3] == kNumAnchors * kOutputChannels) {
        layout = HEAD_LAYOUT_NHWC_FLAT;
        h = dims[1];
        w = dims[2];
      } else if (dims[1] == kNumAnchors * kOutputChannels) {
        layout = HEAD_LAYOUT_NCHW_FLAT;
        h = dims[2];
        w = dims[3];
      }
    }

    if (layout == HEAD_LAYOUT_NONE || h <= 0 || w <= 0) return false;
    head.h = h;
    head.w = w;
    head.data.resize(static_cast<size_t>(h * w * kNumAnchors * kOutputChannels));

    const uint8_t *base = reinterpret_cast<const uint8_t *>(tensor.sysMem.virAddr);
    for (int y = 0; y < h; ++y) {
      for (int x = 0; x < w; ++x) {
        for (int a = 0; a < kNumAnchors; ++a) {
          for (int c = 0; c < kOutputChannels; ++c) {
            int index[kMaxDims] = {0};
            size_t byte_offset = 0;
            if (layout == HEAD_LAYOUT_NAHWC) {
              index[0] = 0;
              index[1] = a;
              index[2] = y;
              index[3] = x;
              index[4] = c;
              byte_offset = static_cast<size_t>(a * stride[1] + y * stride[2] +
                                                x * stride[3] + c * stride[4]);
            } else if (layout == HEAD_LAYOUT_NHWAC) {
              index[0] = 0;
              index[1] = y;
              index[2] = x;
              index[3] = a;
              index[4] = c;
              byte_offset = static_cast<size_t>(y * stride[1] + x * stride[2] +
                                                a * stride[3] + c * stride[4]);
            } else if (layout == HEAD_LAYOUT_NHWC_FLAT) {
              int ch = a * kOutputChannels + c;
              index[0] = 0;
              index[1] = y;
              index[2] = x;
              index[3] = ch;
              byte_offset = static_cast<size_t>(y * stride[1] + x * stride[2] +
                                                ch * stride[3]);
            } else if (layout == HEAD_LAYOUT_NCHW_FLAT) {
              int ch = a * kOutputChannels + c;
              index[0] = 0;
              index[1] = ch;
              index[2] = y;
              index[3] = x;
              byte_offset = static_cast<size_t>(ch * stride[1] + y * stride[2] +
                                                x * stride[3]);
            }

            float raw = ReadRawValueAsFloat(prop, base + byte_offset);
            float val = DequantizeIfNeeded(prop, raw, index, ndims);
            size_t out_idx =
                static_cast<size_t>(((y * w + x) * kNumAnchors + a) * kOutputChannels + c);
            head.data[out_idx] = val;
          }
        }
      }
    }
    return true;
  }

  void ProjectBoxToOrigin(const LetterBoxInfo &lb_info, float &x1, float &y1,
                          float &x2, float &y2) const {
    x1 = (x1 - lb_info.tx) / lb_info.scale_x;
    y1 = (y1 - lb_info.ty) / lb_info.scale_y;
    x2 = (x2 - lb_info.tx) / lb_info.scale_x;
    y2 = (y2 - lb_info.ty) / lb_info.scale_y;

    x1 = ClipFloat(x1, 0.0f, static_cast<float>(lb_info.orig_w - 1));
    y1 = ClipFloat(y1, 0.0f, static_cast<float>(lb_info.orig_h - 1));
    x2 = ClipFloat(x2, 0.0f, static_cast<float>(lb_info.orig_w - 1));
    y2 = ClipFloat(y2, 0.0f, static_cast<float>(lb_info.orig_h - 1));
  }

  int DecodeOneHead(const YoloHead &head, int scale_index,
                    const LetterBoxInfo &lb_info,
                    std::vector<Detection> &raw_dets) const {
    if (scale_index < 0 || scale_index >= kStrideCount) return -1;
    float stride = kStrides[scale_index];
    float input_stride_h = static_cast<float>(lb_info.input_h) / static_cast<float>(head.h);
    float input_stride_w = static_cast<float>(lb_info.input_w) / static_cast<float>(head.w);
    if (std::fabs(input_stride_h - stride) > 0.5f ||
        std::fabs(input_stride_w - stride) > 0.5f) {
      LOGW("head {}x{} inferred stride({:.3f},{:.3f}) differs from anchor stride {:.3f}",
           head.w, head.h, input_stride_w, input_stride_h, stride);
    }

    for (int y = 0; y < head.h; ++y) {
      for (int x = 0; x < head.w; ++x) {
        for (int a = 0; a < kNumAnchors; ++a) {
          size_t base_idx =
              static_cast<size_t>(((y * head.w + x) * kNumAnchors + a) * kOutputChannels);
          const float *ptr = &head.data[base_idx];

          float objectness = Sigmoid(ptr[4]);
          if (objectness < static_cast<float>(FLAGS_score_threshold)) continue;

          float best_cls_score = 0.0f;
          int best_cls = -1;
          for (int c = 0; c < kNumClasses; ++c) {
            float cls_score = Sigmoid(ptr[5 + c]);
            if (cls_score > best_cls_score) {
              best_cls_score = cls_score;
              best_cls = c;
            }
          }

          float score = objectness * best_cls_score;
          if (best_cls < 0 || score < static_cast<float>(FLAGS_score_threshold)) {
            continue;
          }

          float bx = (Sigmoid(ptr[0]) * 2.0f - 0.5f + static_cast<float>(x)) * stride;
          float by = (Sigmoid(ptr[1]) * 2.0f - 0.5f + static_cast<float>(y)) * stride;
          float bw = std::pow(Sigmoid(ptr[2]) * 2.0f, 2.0f) *
                     kAnchors[scale_index][a][0];
          float bh = std::pow(Sigmoid(ptr[3]) * 2.0f, 2.0f) *
                     kAnchors[scale_index][a][1];

          float x1 = bx - bw * 0.5f;
          float y1 = by - bh * 0.5f;
          float x2 = bx + bw * 0.5f;
          float y2 = by + bh * 0.5f;
          ProjectBoxToOrigin(lb_info, x1, y1, x2, y2);
          if (x2 <= x1 || y2 <= y1) continue;

          Detection det;
          det.x1 = x1;
          det.y1 = y1;
          det.x2 = x2;
          det.y2 = y2;
          det.score = score;
          det.cls_id = best_cls;
          raw_dets.push_back(det);
        }
      }
    }
    return 0;
  }

  int DecodeOutputs(const LetterBoxInfo &lb_info,
                    std::vector<Detection> &detections) {
    std::vector<YoloHead> heads;
    heads.reserve(static_cast<size_t>(output_count_));
    for (int i = 0; i < output_count_; ++i) {
      YoloHead head;
      if (ExtractHeadData(output_tensors_[i], head)) {
        heads.push_back(head);
      }
    }
    if (heads.empty()) {
      LOGE("no valid YOLOv7 output head parsed, please check model output shapes");
      return -1;
    }

    std::sort(heads.begin(), heads.end(), [](const YoloHead &a, const YoloHead &b) {
      return a.h * a.w > b.h * b.w;
    });

    std::vector<Detection> raw_dets;
    int head_count = std::min(static_cast<int>(heads.size()), kStrideCount);
    for (int i = 0; i < head_count; ++i) {
      HB_CHECK_SUCCESS(DecodeOneHead(heads[i], i, lb_info, raw_dets),
                       "DecodeOneHead failed");
    }

    detections = ClassAwareNms(raw_dets, static_cast<float>(FLAGS_nms_threshold),
                               FLAGS_max_detections);
    LOGI("decoded raw detections: {}, final detections after NMS: {}",
         raw_dets.size(), detections.size());
    return 0;
  }

  void Release() {
    if (vp_src_mem_.virAddr != NULL) {
      hbUCPFree(&vp_src_mem_);
      vp_src_mem_.virAddr = NULL;
      vp_src_mem_.phyAddr = 0;
      vp_src_mem_.memSize = 0;
    }
    vp_src_w_ = 0;
    vp_src_h_ = 0;
    vp_src_stride_ = 0;

    for (size_t i = 0; i < input_tensors_.size(); ++i) {
      if (input_tensors_[i].sysMem.virAddr != NULL) {
        hbUCPFree(&input_tensors_[i].sysMem);
        input_tensors_[i].sysMem.virAddr = NULL;
      }
    }
    for (size_t i = 0; i < output_tensors_.size(); ++i) {
      if (output_tensors_[i].sysMem.virAddr != NULL) {
        hbUCPFree(&output_tensors_[i].sysMem);
        output_tensors_[i].sysMem.virAddr = NULL;
      }
    }
    input_tensors_.clear();
    output_tensors_.clear();

    if (packed_dnn_handle_ != NULL) {
      hbDNNRelease(packed_dnn_handle_);
      packed_dnn_handle_ = NULL;
    }
    dnn_handle_ = NULL;
    initialized_ = false;
  }

 private:
  hbDNNPackedHandle_t packed_dnn_handle_;
  hbDNNHandle_t dnn_handle_;
  std::vector<hbDNNTensor> input_tensors_;
  std::vector<hbDNNTensor> output_tensors_;
  int input_count_;
  int output_count_;
  int input_h_;
  int input_w_;
  hbUCPSysMem vp_src_mem_;
  int vp_src_w_;
  int vp_src_h_;
  int vp_src_stride_;
  bool initialized_;
};

int RunSingleImage(YoloV7Runner &runner,
                   const std::vector<std::string> &class_names) {
  cv::Mat image = cv::imread(FLAGS_image_file, cv::IMREAD_COLOR);
  if (image.empty()) {
    LOGE("failed to read image: {}", FLAGS_image_file);
    return -1;
  }

  std::vector<Detection> detections;
  StageLatency latency;
  HB_CHECK_SUCCESS(runner.Infer(image, detections, &latency), "runner.Infer failed");

  if (FLAGS_save_labels) {
    HB_CHECK_SUCCESS(EnsureDirExists(FLAGS_label_output_dir),
                     "EnsureDirExists label_output_dir failed");
    std::string label_path =
        JoinPath(FLAGS_label_output_dir, GetStem(FLAGS_image_file) + ".txt");
    HB_CHECK_SUCCESS(WriteYoloLabels(label_path, detections, image.cols, image.rows),
                     "WriteYoloLabels failed");
  }

  if (FLAGS_save_visualization) {
    DrawDetections(image, detections, class_names);
    if (!cv::imwrite(FLAGS_output_image, image)) {
      LOGE("failed to write output image: {}", FLAGS_output_image);
      return -1;
    }
  }
  if (!FLAGS_output_json.empty()) {
    std::vector<PredictionRecord> records;
    records.reserve(detections.size());
    for (size_t i = 0; i < detections.size(); ++i) {
      PredictionRecord record;
      record.image_path = FLAGS_image_file;
      record.image_name = GetBaseName(FLAGS_image_file);
      record.det = detections[i];
      records.push_back(record);
    }
    HB_CHECK_SUCCESS(WritePredictionJson(FLAGS_output_json, records),
                     "WritePredictionJson failed");
  }
  LOGI("single-image latency(ms): preprocess={:.3f}, infer={:.3f}, "
       "postprocess={:.3f}, total={:.3f}",
       latency.preprocess_ms, latency.infer_ms, latency.postprocess_ms,
       latency.total_ms);
  LOGI("single-image mode done. detections={}, result={}", detections.size(),
       FLAGS_save_visualization ? FLAGS_output_image : "(visualization disabled)");
  return 0;
}

int RunSingleYuv(YoloV7Runner &runner,
                 const std::vector<std::string> &class_names) {
  std::vector<uint8_t> nv12;
  HB_CHECK_SUCCESS(ReadNv12File(FLAGS_yuv_file, FLAGS_yuv_width,
                                FLAGS_yuv_height, nv12),
                   "ReadNv12File failed");

  const int y_size = FLAGS_yuv_width * FLAGS_yuv_height;
  std::vector<Detection> detections;
  StageLatency latency;
  HB_CHECK_SUCCESS(runner.InferNv12(nv12.data(), nv12.data() + y_size,
                                    FLAGS_yuv_width, FLAGS_yuv_height,
                                    FLAGS_yuv_width, FLAGS_yuv_width,
                                    detections, &latency),
                   "runner.InferNv12 failed");

  if (FLAGS_save_labels) {
    HB_CHECK_SUCCESS(EnsureDirExists(FLAGS_label_output_dir),
                     "EnsureDirExists label_output_dir failed");
    std::string label_path =
        JoinPath(FLAGS_label_output_dir, GetStem(FLAGS_yuv_file) + ".txt");
    HB_CHECK_SUCCESS(WriteYoloLabels(label_path, detections, FLAGS_yuv_width,
                                     FLAGS_yuv_height),
                     "WriteYoloLabels failed");
  }

  if (FLAGS_save_visualization) {
    cv::Mat nv12_mat(FLAGS_yuv_height * 3 / 2, FLAGS_yuv_width, CV_8UC1,
                     nv12.data());
    cv::Mat image;
    cv::cvtColor(nv12_mat, image, cv::COLOR_YUV2BGR_NV12);
    DrawDetections(image, detections, class_names);
    if (!cv::imwrite(FLAGS_output_image, image)) {
      LOGE("failed to write output image: {}", FLAGS_output_image);
      return -1;
    }
  }
  if (!FLAGS_output_json.empty()) {
    std::vector<PredictionRecord> records;
    records.reserve(detections.size());
    for (size_t i = 0; i < detections.size(); ++i) {
      PredictionRecord record;
      record.image_path = FLAGS_yuv_file;
      record.image_name = GetBaseName(FLAGS_yuv_file);
      record.det = detections[i];
      records.push_back(record);
    }
    HB_CHECK_SUCCESS(WritePredictionJson(FLAGS_output_json, records),
                     "WritePredictionJson failed");
  }
  LOGI("single-NV12 latency(ms): preprocess={:.3f}, infer={:.3f}, "
       "postprocess={:.3f}, total={:.3f}",
       latency.preprocess_ms, latency.infer_ms, latency.postprocess_ms,
       latency.total_ms);
  LOGI("single-NV12 mode done. detections={}, result={}", detections.size(),
       FLAGS_save_visualization ? FLAGS_output_image : "(visualization disabled)");
  return 0;
}

int RunImageDirectory(YoloV7Runner &runner,
                      const std::vector<std::string> &class_names) {
  std::vector<std::string> images;
  HB_CHECK_SUCCESS(CollectImages(FLAGS_image_dir, images), "CollectImages failed");
  if (images.empty()) {
    LOGE("image_dir has no supported images: {}", FLAGS_image_dir);
    return -1;
  }
  if (FLAGS_save_visualization) {
    HB_CHECK_SUCCESS(EnsureDirExists(FLAGS_output_dir), "EnsureDirExists failed");
  }
  if (FLAGS_save_labels) {
    HB_CHECK_SUCCESS(EnsureDirExists(FLAGS_label_output_dir),
                     "EnsureDirExists label_output_dir failed");
  }

  if (FLAGS_warmup_count > 0) {
    cv::Mat warmup = cv::imread(images[0], cv::IMREAD_COLOR);
    if (!warmup.empty()) {
      for (int i = 0; i < FLAGS_warmup_count; ++i) {
        std::vector<Detection> dets;
        runner.Infer(warmup, dets, NULL);
      }
      LOGI("warmup done, count={}", FLAGS_warmup_count);
    }
  }

  LatencyAccumulator latency_acc;
  std::vector<PredictionRecord> prediction_records;
  int processed = 0;
  int failed = 0;
  int round = 0;
  while (FLAGS_loop_count <= 0 || round < FLAGS_loop_count) {
    ++round;
    for (size_t i = 0; i < images.size(); ++i) {
      const std::string &img_path = images[i];
      cv::Mat image = cv::imread(img_path, cv::IMREAD_COLOR);
      if (image.empty()) {
        LOGW("skip unreadable image: {}", img_path);
        ++failed;
        continue;
      }

      std::vector<Detection> detections;
      StageLatency latency;
      int ret = runner.Infer(image, detections, &latency);
      if (ret != 0) {
        LOGW("infer failed on image: {}", img_path);
        ++failed;
        continue;
      }
      AddLatency(latency_acc, latency);

      if (!FLAGS_output_json.empty()) {
        for (size_t det_idx = 0; det_idx < detections.size(); ++det_idx) {
          PredictionRecord record;
          record.image_path = img_path;
          record.image_name = GetBaseName(img_path);
          record.det = detections[det_idx];
          prediction_records.push_back(record);
        }
      }

      if (FLAGS_save_labels) {
        std::string label_path =
            JoinPath(FLAGS_label_output_dir, GetStem(img_path) + ".txt");
        HB_CHECK_SUCCESS(WriteYoloLabels(label_path, detections, image.cols, image.rows),
                         "WriteYoloLabels failed");
      }

      if (FLAGS_save_visualization) {
        DrawDetections(image, detections, class_names);
        std::string out_name = GetStem(img_path) + "_result.jpg";
        std::string out_path = JoinPath(FLAGS_output_dir, out_name);
        if (!cv::imwrite(out_path, image)) {
          LOGW("failed to write output image: {}", out_path);
        }
      }

      ++processed;
      if (FLAGS_log_every > 0 && (processed % FLAGS_log_every) == 0) {
        LOGI("loop progress: processed={}, failed={}, current_round={}", processed,
             failed, round);
        LogLatencySummary("loop progress", latency_acc);
      }
      if (FLAGS_loop_sleep_ms > 0) {
        usleep(static_cast<useconds_t>(FLAGS_loop_sleep_ms) * 1000);
      }
    }
  }

  LOGI("directory mode done. processed={}, failed={}, output_dir={}", processed, failed,
       FLAGS_save_visualization ? FLAGS_output_dir : "(visualization disabled)");
  if (!FLAGS_output_json.empty()) {
    HB_CHECK_SUCCESS(WritePredictionJson(FLAGS_output_json, prediction_records),
                     "WritePredictionJson failed");
  }
  LogLatencySummary("directory final", latency_acc);
  return 0;
}

}  // namespace

int main(int argc, char **argv) {
  gflags::SetUsageMessage(argv[0]);
  gflags::ParseCommandLineFlags(&argc, &argv, true);
  std::cout << gflags::GetArgv() << std::endl;

  hobot::hlog::HobotLog::Instance()->SetLogLevel(
      "DNN_BASIC_SAMPLE", static_cast<hobot::hlog::LogLevel>(FLAGS_log_level));

  if (FLAGS_model_file.empty()) {
    LOGE("please set --model_file");
    return -1;
  }
  if (FLAGS_yuv_file.empty() && FLAGS_image_file.empty() && FLAGS_image_dir.empty()) {
    LOGE("please set --yuv_file, --image_file or --image_dir");
    return -1;
  }
  if (!FLAGS_yuv_file.empty() && !FLAGS_image_dir.empty()) {
    LOGE("--yuv_file is single-frame mode and cannot be used with --image_dir");
    return -1;
  }
  if (!FLAGS_yuv_file.empty() &&
      (FLAGS_yuv_width <= 0 || FLAGS_yuv_height <= 0)) {
    LOGE("please set positive --yuv_width and --yuv_height for --yuv_file");
    return -1;
  }

  std::vector<std::string> class_names;
  LoadClassNames(FLAGS_class_names_file, class_names);

  YoloV7Runner runner;
  int ret = runner.Init(FLAGS_model_file);
  if (ret != 0) return ret;

  if (!FLAGS_yuv_file.empty()) {
    ret = RunSingleYuv(runner, class_names);
  } else if (!FLAGS_image_dir.empty()) {
    ret = RunImageDirectory(runner, class_names);
  } else {
    ret = RunSingleImage(runner, class_names);
  }
  return ret;
}
