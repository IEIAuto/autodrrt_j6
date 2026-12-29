// Copyright (c) 2026 Horizon Robotics.All Rights Reserved.
//
// The material in this file is confidential and contains trade secrets
// of Horizon Robotics Inc. This is proprietary information owned by
// Horizon Robotics Inc. No part of this work may be disclosed,
// reproduced, copied, transmitted, or used in any way for any purpose,
// without the express written permission of Horizon Robotics Inc.

// YOLO11 instance-segmentation C++ sample for J6.
//
// Main features:
// 1) NV12 input pipeline with VP RoiResize letterbox(640x640, pad=114):
//    BGR -> RGB -> NV12 -> VP RoiResize
// 2) Decoder aligned with yolo11_rdk/postprocess.py:
//    multi-scale cls/bbox/mask heads + proto, DFL bbox decode, class-aware NMS,
//    mask compose/crop/resize.
// 3) Loop inference support for board-side continuous run.

#include <algorithm>
#include <cctype>
#include <climits>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <map>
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

DEFINE_string(model_file, "", "YOLO11 model file(.hbm) path");
DEFINE_string(image_file, "", "Single input image path");
DEFINE_string(image_dir, "", "Input image directory for loop inference");
DEFINE_string(output_image, "yolo11_result.jpg",
              "Output image path for single-image mode");
DEFINE_string(output_dir, "./results",
              "Output directory for directory/loop mode");
DEFINE_string(class_names_file, "", "Optional class names file, one label per line");
DEFINE_string(strides, "8,16,32", "YOLO11 decode strides, e.g. 8,16,32");

DEFINE_double(score_threshold, 0.25, "Detection confidence threshold");
DEFINE_double(nms_threshold, 0.70, "NMS IoU threshold");
DEFINE_double(mask_threshold, 0.50, "Mask binarization threshold");
DEFINE_double(vis_mask_alpha, 0.35, "Mask overlay alpha in visualization");
DEFINE_int32(max_detections, 300, "Max detections after NMS");
DEFINE_int32(loop_count, 1,
             "How many rounds to iterate input images. <=0 means infinite loop");
DEFINE_int32(loop_sleep_ms, 0, "Sleep milliseconds between loop rounds");
DEFINE_int32(warmup_count, 0, "Warmup runs before formal loop (single image reused)");
DEFINE_int32(log_every, 20, "Print latency summary every N processed images");
DEFINE_bool(save_visualization, true, "Whether to save visualization images");
DEFINE_bool(save_labels, false, "Whether to save YOLO-seg labels for each image");
DEFINE_bool(draw_bbox, false, "Whether to draw bbox lines");
DEFINE_bool(draw_label, false, "Whether to draw class labels");
DEFINE_bool(draw_contour, false, "Whether to draw mask contours");
DEFINE_bool(profile_detail, true, "Print detailed latency breakdown");
DEFINE_string(label_output_dir, "./labels",
              "Output directory for YOLO-seg label txt files");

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
const int kMaskProtoChannels = 32;

const char *kDefaultClassNames[] = {
    "pedestrian",   "rider",       "car",        "bus",
    "truck",        "construction", "traffic_cone", "curb",
    "shurb",        "vendors",      "smoke",      "fire",
    "leaf",         "bottle",       "trash_bag",  "paper_ball"};

struct Detection {
  float x1;
  float y1;
  float x2;
  float y2;
  float score;
  int cls_id;
  cv::Mat mask;  // CV_8UC1, original-image resolution.
};

struct Candidate {
  float x1;
  float y1;
  float x2;
  float y2;
  float score;
  int cls_id;
  std::vector<float> coeff;  // mask coefficients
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

struct FeatureMap {
  int h;
  int w;
  int c;
  std::vector<float> hwc_data;
  FeatureMap() : h(0), w(0), c(0) {}
};

struct ScaleHeads {
  bool has_cls;
  bool has_bbox;
  bool has_mask;
  FeatureMap cls;
  FeatureMap bbox;
  FeatureMap mask;
  ScaleHeads() : has_cls(false), has_bbox(false), has_mask(false) {}
};

struct StageLatency {
  double preprocess_ms;
  double infer_ms;
  double postprocess_ms;
  double total_ms;

  double pre_resize_ms;
  double pre_color_convert_ms;
  double pre_memcpy_ms;
  double pre_cache_flush_ms;

  double infer_hbdnn_infer_ms;
  double infer_submit_ms;
  double infer_wait_ms;
  double infer_release_ms;
  double infer_cache_invalidate_ms;

  double post_parse_feature_ms;
  double post_group_heads_ms;
  double post_decode_candidate_ms;
  double post_nms_ms;
  double post_mask_ms;

  StageLatency()
      : preprocess_ms(0.0),
        infer_ms(0.0),
        postprocess_ms(0.0),
        total_ms(0.0),
        pre_resize_ms(0.0),
        pre_color_convert_ms(0.0),
        pre_memcpy_ms(0.0),
        pre_cache_flush_ms(0.0),
        infer_hbdnn_infer_ms(0.0),
        infer_submit_ms(0.0),
        infer_wait_ms(0.0),
        infer_release_ms(0.0),
        infer_cache_invalidate_ms(0.0),
        post_parse_feature_ms(0.0),
        post_group_heads_ms(0.0),
        post_decode_candidate_ms(0.0),
        post_nms_ms(0.0),
        post_mask_ms(0.0) {}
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

  double pre_resize_sum;
  double pre_color_convert_sum;
  double pre_memcpy_sum;
  double pre_cache_flush_sum;

  double infer_hbdnn_infer_sum;
  double infer_submit_sum;
  double infer_wait_sum;
  double infer_release_sum;
  double infer_cache_invalidate_sum;

  double post_parse_feature_sum;
  double post_group_heads_sum;
  double post_decode_candidate_sum;
  double post_nms_sum;
  double post_mask_sum;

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
        total_max(0.0),
        pre_resize_sum(0.0),
        pre_color_convert_sum(0.0),
        pre_memcpy_sum(0.0),
        pre_cache_flush_sum(0.0),
        infer_hbdnn_infer_sum(0.0),
        infer_submit_sum(0.0),
        infer_wait_sum(0.0),
        infer_release_sum(0.0),
        infer_cache_invalidate_sum(0.0),
        post_parse_feature_sum(0.0),
        post_group_heads_sum(0.0),
        post_decode_candidate_sum(0.0),
        post_nms_sum(0.0),
        post_mask_sum(0.0) {}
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

  acc.pre_resize_sum += lat.pre_resize_ms;
  acc.pre_color_convert_sum += lat.pre_color_convert_ms;
  acc.pre_memcpy_sum += lat.pre_memcpy_ms;
  acc.pre_cache_flush_sum += lat.pre_cache_flush_ms;

  acc.infer_hbdnn_infer_sum += lat.infer_hbdnn_infer_ms;
  acc.infer_submit_sum += lat.infer_submit_ms;
  acc.infer_wait_sum += lat.infer_wait_ms;
  acc.infer_release_sum += lat.infer_release_ms;
  acc.infer_cache_invalidate_sum += lat.infer_cache_invalidate_ms;

  acc.post_parse_feature_sum += lat.post_parse_feature_ms;
  acc.post_group_heads_sum += lat.post_group_heads_ms;
  acc.post_decode_candidate_sum += lat.post_decode_candidate_ms;
  acc.post_nms_sum += lat.post_nms_ms;
  acc.post_mask_sum += lat.post_mask_ms;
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

  if (FLAGS_profile_detail) {
    LOGI("{} detail avg(ms) preprocess: resize+letterbox={:.3f}, color={:.3f}, "
         "copy={:.3f}, cache_flush={:.3f}",
         prefix, acc.pre_resize_sum * inv, acc.pre_color_convert_sum * inv,
         acc.pre_memcpy_sum * inv, acc.pre_cache_flush_sum * inv);
    LOGI("{} detail avg(ms) infer: hbdnn_infer={:.3f}, submit={:.3f}, wait={:.3f}, "
         "release={:.3f}, cache_invalidate={:.3f}",
         prefix, acc.infer_hbdnn_infer_sum * inv, acc.infer_submit_sum * inv,
         acc.infer_wait_sum * inv, acc.infer_release_sum * inv,
         acc.infer_cache_invalidate_sum * inv);
    LOGI("{} detail avg(ms) post: parse={:.3f}, group={:.3f}, decode={:.3f}, "
         "nms={:.3f}, mask={:.3f}",
         prefix, acc.post_parse_feature_sum * inv, acc.post_group_heads_sum * inv,
         acc.post_decode_candidate_sum * inv, acc.post_nms_sum * inv,
         acc.post_mask_sum * inv);
  }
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

float DflExpectedValue(const float *logits, int len) {
  if (len <= 0) return 0.0f;
  float maxv = logits[0];
  for (int i = 1; i < len; ++i) {
    if (logits[i] > maxv) maxv = logits[i];
  }
  float sum = 0.0f;
  float expect = 0.0f;
  for (int i = 0; i < len; ++i) {
    float e = std::exp(logits[i] - maxv);
    sum += e;
    expect += e * static_cast<float>(i);
  }
  if (sum <= 1e-12f) return 0.0f;
  return expect / sum;
}

float ComputeIoU(const Candidate &a, const Candidate &b) {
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

std::vector<int> ClassAwareNms(const std::vector<Candidate> &cands, float iou_thr,
                               int max_det) {
  std::vector<int> order(cands.size());
  for (size_t i = 0; i < cands.size(); ++i) order[i] = static_cast<int>(i);
  std::sort(order.begin(), order.end(), [&cands](int a, int b) {
    return cands[a].score > cands[b].score;
  });

  std::vector<int> keep;
  keep.reserve(order.size());
  for (size_t i = 0; i < order.size(); ++i) {
    int idx = order[i];
    bool accept = true;
    for (size_t j = 0; j < keep.size(); ++j) {
      int kept_idx = keep[j];
      if (cands[kept_idx].cls_id != cands[idx].cls_id) continue;
      if (ComputeIoU(cands[idx], cands[kept_idx]) > iou_thr) {
        accept = false;
        break;
      }
    }
    if (!accept) continue;
    keep.push_back(idx);
    if (max_det > 0 && static_cast<int>(keep.size()) >= max_det) break;
  }
  return keep;
}

cv::Scalar MakeColor(int class_id) {
  // HSV-style deterministic color with golden-ratio increment.
  const double hue = std::fmod(static_cast<double>(class_id) * 0.61803398875, 1.0);
  const int h = static_cast<int>(hue * 179.0);
  cv::Mat hsv(1, 1, CV_8UC3, cv::Scalar(h, 190, 255));
  cv::Mat bgr;
  cv::cvtColor(hsv, bgr, cv::COLOR_HSV2BGR);
  cv::Vec3b c = bgr.at<cv::Vec3b>(0, 0);
  return cv::Scalar(c[0], c[1], c[2]);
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

void NormalizeStride(const int *dims, int ndims, int elem_bytes, int *stride) {
  for (int i = 0; i < ndims; ++i) stride[i] = -1;
  stride[ndims - 1] = elem_bytes;
  for (int i = ndims - 2; i >= 0; --i) {
    stride[i] = stride[i + 1] * dims[i + 1];
  }
}

bool DecideNhwc(const hbDNNTensorProperties &prop, const int *dims, int ndims,
                bool &is_nhwc, int &h, int &w, int &c) {
  int qa = prop.quantizeAxis;
  if (ndims == 4) {
    bool nhwc = false;
    if (qa == 3) {
      nhwc = true;
    } else if (qa == 1) {
      nhwc = false;
    } else if (dims[1] == dims[2] && dims[2] != dims[3]) {
      nhwc = true;
    } else if (dims[2] == dims[3] && dims[1] != dims[2]) {
      nhwc = false;
    } else if (dims[3] <= 64 && dims[1] > 64) {
      nhwc = true;
    } else if (dims[1] <= 64 && dims[3] > 64) {
      nhwc = false;
    } else {
      nhwc = true;
    }

    if (nhwc) {
      h = dims[1];
      w = dims[2];
      c = dims[3];
    } else {
      h = dims[2];
      w = dims[3];
      c = dims[1];
    }
    is_nhwc = nhwc;
    return (h > 0 && w > 0 && c > 0);
  }

  if (ndims == 3) {
    bool nhwc = false;
    if (qa == 2) {
      nhwc = true;
    } else if (qa == 0) {
      nhwc = false;
    } else if (dims[0] == dims[1] && dims[1] != dims[2]) {
      nhwc = true;
    } else if (dims[1] == dims[2] && dims[0] != dims[1]) {
      nhwc = false;
    } else if (dims[2] <= 64 && dims[0] > 64) {
      nhwc = true;
    } else {
      nhwc = false;
    }

    if (nhwc) {
      h = dims[0];
      w = dims[1];
      c = dims[2];
    } else {
      h = dims[1];
      w = dims[2];
      c = dims[0];
    }
    is_nhwc = nhwc;
    return (h > 0 && w > 0 && c > 0);
  }

  return false;
}

bool TensorToHwcFeature(const hbDNNTensor &tensor, FeatureMap &feature) {
  const hbDNNTensorProperties &prop = tensor.properties;
  int ndims = prop.validShape.numDimensions;
  if (ndims < 3 || ndims > 4) return false;

  int dims[kMaxDims] = {0};
  int stride[kMaxDims] = {0};
  for (int i = 0; i < ndims; ++i) {
    dims[i] = prop.validShape.dimensionSize[i];
    stride[i] = prop.stride[i];
  }

  const int elem_bytes = GetTensorTypeBytes(prop.tensorType);
  if (elem_bytes <= 0) return false;

  bool has_neg_stride = false;
  for (int i = 0; i < ndims; ++i) {
    if (stride[i] <= 0) {
      has_neg_stride = true;
      break;
    }
  }
  if (has_neg_stride) {
    int packed_stride[kMaxDims] = {0};
    NormalizeStride(dims, ndims, elem_bytes, packed_stride);
    for (int i = 0; i < ndims; ++i) stride[i] = packed_stride[i];
  }

  bool is_nhwc = false;
  int h = 0;
  int w = 0;
  int c = 0;
  if (!DecideNhwc(prop, dims, ndims, is_nhwc, h, w, c)) return false;

  feature.h = h;
  feature.w = w;
  feature.c = c;
  feature.hwc_data.resize(static_cast<size_t>(h * w * c));

  const uint8_t *base = reinterpret_cast<const uint8_t *>(tensor.sysMem.virAddr);
  if (base == NULL) return false;

  if (ndims == 4 && is_nhwc) {
    for (int y = 0; y < h; ++y) {
      for (int x = 0; x < w; ++x) {
        for (int ch = 0; ch < c; ++ch) {
          int index[kMaxDims] = {0, y, x, ch, 0, 0, 0, 0};
          int byte_offset = y * stride[1] + x * stride[2] + ch * stride[3];
          float raw = ReadRawValueAsFloat(prop, base + byte_offset);
          float val = DequantizeIfNeeded(prop, raw, index, ndims);
          feature.hwc_data[(y * w + x) * c + ch] = val;
        }
      }
    }
    return true;
  }

  if (ndims == 4 && !is_nhwc) {
    for (int y = 0; y < h; ++y) {
      for (int x = 0; x < w; ++x) {
        for (int ch = 0; ch < c; ++ch) {
          int index[kMaxDims] = {0, ch, y, x, 0, 0, 0, 0};
          int byte_offset = ch * stride[1] + y * stride[2] + x * stride[3];
          float raw = ReadRawValueAsFloat(prop, base + byte_offset);
          float val = DequantizeIfNeeded(prop, raw, index, ndims);
          feature.hwc_data[(y * w + x) * c + ch] = val;
        }
      }
    }
    return true;
  }

  if (ndims == 3 && is_nhwc) {
    for (int y = 0; y < h; ++y) {
      for (int x = 0; x < w; ++x) {
        for (int ch = 0; ch < c; ++ch) {
          int index[kMaxDims] = {y, x, ch, 0, 0, 0, 0, 0};
          int byte_offset = y * stride[0] + x * stride[1] + ch * stride[2];
          float raw = ReadRawValueAsFloat(prop, base + byte_offset);
          float val = DequantizeIfNeeded(prop, raw, index, ndims);
          feature.hwc_data[(y * w + x) * c + ch] = val;
        }
      }
    }
    return true;
  }

  if (ndims == 3 && !is_nhwc) {
    for (int y = 0; y < h; ++y) {
      for (int x = 0; x < w; ++x) {
        for (int ch = 0; ch < c; ++ch) {
          int index[kMaxDims] = {ch, y, x, 0, 0, 0, 0, 0};
          int byte_offset = ch * stride[0] + y * stride[1] + x * stride[2];
          float raw = ReadRawValueAsFloat(prop, base + byte_offset);
          float val = DequantizeIfNeeded(prop, raw, index, ndims);
          feature.hwc_data[(y * w + x) * c + ch] = val;
        }
      }
    }
    return true;
  }

  return false;
}

int ParseStrides(const std::string &raw, std::vector<int> &strides) {
  strides.clear();
  std::stringstream ss(raw);
  std::string tok;
  while (std::getline(ss, tok, ',')) {
    tok = Trim(tok);
    if (tok.empty()) continue;
    int v = std::atoi(tok.c_str());
    if (v <= 0) {
      LOGE("invalid stride value: {}", tok);
      return -1;
    }
    strides.push_back(v);
  }
  if (strides.empty()) {
    LOGE("no valid stride parsed from {}", raw);
    return -1;
  }
  return 0;
}

int LoadClassNames(const std::string &file_path, std::vector<std::string> &names) {
  names.clear();
  if (!file_path.empty()) {
    std::ifstream ifs(file_path.c_str());
    if (!ifs.is_open()) {
      LOGW("class names file open failed: {}, fallback to defaults", file_path);
    } else {
      std::string line;
      while (std::getline(ifs, line)) {
        line = Trim(line);
        if (!line.empty()) names.push_back(line);
      }
      if (!names.empty()) {
        LOGI("loaded {} class names from {}", names.size(), file_path);
        return 0;
      }
    }
  }

  const size_t default_count = sizeof(kDefaultClassNames) / sizeof(kDefaultClassNames[0]);
  for (size_t i = 0; i < default_count; ++i) {
    names.push_back(kDefaultClassNames[i]);
  }
  LOGI("use built-in class names, count={}", names.size());
  return 0;
}

void DrawDetections(cv::Mat &image, const std::vector<Detection> &dets,
                    const std::vector<std::string> &class_names) {
  cv::Mat overlay = image.clone();
  cv::Mat canvas = image.clone();

  for (size_t i = 0; i < dets.size(); ++i) {
    const Detection &d = dets[i];
    cv::Scalar color = MakeColor(d.cls_id);

    if (!d.mask.empty()) {
      overlay.setTo(color, d.mask);
      if (FLAGS_draw_contour) {
        std::vector<std::vector<cv::Point> > contours;
        cv::findContours(d.mask, contours, cv::RETR_EXTERNAL, cv::CHAIN_APPROX_SIMPLE);
        if (!contours.empty()) {
          cv::drawContours(canvas, contours, -1, color, 2, cv::LINE_AA);
        }
      }
    }

    if (FLAGS_draw_bbox) {
      cv::Point p1(static_cast<int>(std::round(d.x1)),
                   static_cast<int>(std::round(d.y1)));
      cv::Point p2(static_cast<int>(std::round(d.x2)),
                   static_cast<int>(std::round(d.y2)));
      cv::rectangle(canvas, p1, p2, color, 2);
    }

    if (FLAGS_draw_label) {
      std::ostringstream oss;
      std::string cls_name =
          (d.cls_id >= 0 && d.cls_id < static_cast<int>(class_names.size()))
              ? class_names[d.cls_id]
              : ("class_" + std::to_string(d.cls_id));
      oss << cls_name << " " << std::fixed << std::setprecision(2) << d.score;

      int base_line = 0;
      cv::Size text_size =
          cv::getTextSize(oss.str(), cv::FONT_HERSHEY_SIMPLEX, 0.5, 1, &base_line);
      int x = std::max(0, static_cast<int>(std::round(d.x1)));
      int y = std::max(text_size.height + 2, static_cast<int>(std::round(d.y1)));
      cv::rectangle(canvas, cv::Point(x, y - text_size.height - 4),
                    cv::Point(x + text_size.width, y + base_line - 4), color, -1);
      cv::putText(canvas, oss.str(), cv::Point(x, y - 4), cv::FONT_HERSHEY_SIMPLEX,
                  0.5, cv::Scalar(0, 0, 0), 1);
    }
  }

  cv::addWeighted(overlay, FLAGS_vis_mask_alpha, canvas, 1.0 - FLAGS_vis_mask_alpha, 0.0,
                  image);
}

void ScaleBoxToOriginal(const LetterBoxInfo &lb, float &x1, float &y1, float &x2,
                        float &y2) {
  x1 = (x1 - lb.tx) / lb.scale_x;
  x2 = (x2 - lb.tx) / lb.scale_x;
  y1 = (y1 - lb.ty) / lb.scale_y;
  y2 = (y2 - lb.ty) / lb.scale_y;

  x1 = ClipFloat(x1, 0.0f, static_cast<float>(lb.orig_w - 1));
  y1 = ClipFloat(y1, 0.0f, static_cast<float>(lb.orig_h - 1));
  x2 = ClipFloat(x2, 0.0f, static_cast<float>(lb.orig_w - 1));
  y2 = ClipFloat(y2, 0.0f, static_cast<float>(lb.orig_h - 1));
}

int ConvertBgrToNv12(const cv::Mat &bgr_image, std::vector<uint8_t> &nv12,
                     int &nv12_width, int &nv12_height) {
  if (bgr_image.empty()) return -1;
  cv::Mat even_bgr;
  nv12_width = bgr_image.cols + (bgr_image.cols % 2);
  nv12_height = bgr_image.rows + (bgr_image.rows % 2);
  if (nv12_width != bgr_image.cols || nv12_height != bgr_image.rows) {
    cv::copyMakeBorder(bgr_image, even_bgr, 0, nv12_height - bgr_image.rows, 0,
                       nv12_width - bgr_image.cols, cv::BORDER_REPLICATE);
  } else {
    even_bgr = bgr_image;
  }
  cv::Mat rgb;
  cv::cvtColor(even_bgr, rgb, cv::COLOR_BGR2RGB);
  cv::Mat yuv_i420;
  cv::cvtColor(rgb, yuv_i420, cv::COLOR_RGB2YUV_I420);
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

int FindRoiResizeFriendlySourceSize(int width, int height, int dst_width,
                                    int dst_height, int &src_width,
                                    int &src_height) {
  if (width <= 0 || height <= 0 || dst_width <= 0 || dst_height <= 0) return -1;
  uint64_t best_cost = std::numeric_limits<uint64_t>::max();
  src_width = width;
  src_height = height;
  for (int extra_w = 0; extra_w <= 64; extra_w += 2) {
    for (int extra_h = 0; extra_h <= 64; extra_h += 2) {
      const int candidate_w = width + extra_w;
      const int candidate_h = height + extra_h;
      const float scale = std::min(static_cast<float>(dst_width) / candidate_w,
                                   static_cast<float>(dst_height) / candidate_h);
      const int resized_w = static_cast<int>(std::round(candidate_w * scale));
      const int resized_h = static_cast<int>(std::round(candidate_h * scale));
      const int pad_w = dst_width - resized_w;
      const int pad_h = dst_height - resized_h;
      if (scale < 1.0f / 32.0f || scale > 32.0f || pad_w < 0 || pad_h < 0 ||
          (pad_w % 4) != 0 || (pad_h % 4) != 0) continue;
      const uint64_t cost = static_cast<uint64_t>(extra_w) * candidate_h +
                            static_cast<uint64_t>(extra_h) * candidate_w;
      if (cost < best_cost) {
        best_cost = cost;
        src_width = candidate_w;
        src_height = candidate_h;
      }
    }
  }
  return best_cost == std::numeric_limits<uint64_t>::max() ? -1 : 0;
}

std::vector<cv::Point> BuildFallbackRectPolygon(const Detection &det, int image_w,
                                                int image_h) {
  std::vector<cv::Point> poly;
  if (image_w <= 0 || image_h <= 0) return poly;
  const int x1 = std::max(0, std::min(image_w - 1, static_cast<int>(std::round(det.x1))));
  const int y1 = std::max(0, std::min(image_h - 1, static_cast<int>(std::round(det.y1))));
  const int x2 = std::max(0, std::min(image_w - 1, static_cast<int>(std::round(det.x2))));
  const int y2 = std::max(0, std::min(image_h - 1, static_cast<int>(std::round(det.y2))));
  if (x2 <= x1 || y2 <= y1) return poly;
  poly.reserve(4);
  poly.push_back(cv::Point(x1, y1));
  poly.push_back(cv::Point(x2, y1));
  poly.push_back(cv::Point(x2, y2));
  poly.push_back(cv::Point(x1, y2));
  return poly;
}

std::vector<cv::Point> ExtractMainContour(const cv::Mat &mask) {
  std::vector<cv::Point> empty;
  if (mask.empty()) return empty;
  cv::Mat mask_u8;
  if (mask.type() == CV_8UC1) {
    mask_u8 = mask;
  } else {
    mask.convertTo(mask_u8, CV_8U);
  }
  cv::Mat temp = mask_u8.clone();
  std::vector<std::vector<cv::Point> > contours;
  cv::findContours(temp, contours, cv::RETR_EXTERNAL, cv::CHAIN_APPROX_SIMPLE);
  if (contours.empty()) return empty;

  int best_idx = -1;
  double best_area = -1.0;
  for (size_t i = 0; i < contours.size(); ++i) {
    if (contours[i].size() < 3) continue;
    double area = std::fabs(cv::contourArea(contours[i]));
    if (area > best_area) {
      best_area = area;
      best_idx = static_cast<int>(i);
    }
  }
  if (best_idx < 0) return empty;
  return contours[static_cast<size_t>(best_idx)];
}

int SaveYoloSegLabels(const std::string &input_image, const std::vector<Detection> &dets,
                      int image_w, int image_h) {
  if (image_w <= 0 || image_h <= 0) {
    LOGW("skip save label due to invalid image size: {}x{}", image_w, image_h);
    return -1;
  }

  std::string out_path =
      JoinPath(FLAGS_label_output_dir, GetStem(input_image) + ".txt");
  std::ofstream ofs(out_path.c_str());
  if (!ofs.is_open()) {
    LOGW("failed to open label file for write: {}", out_path);
    return -1;
  }
  ofs << std::fixed << std::setprecision(9);

  int line_count = 0;
  for (size_t i = 0; i < dets.size(); ++i) {
    const Detection &det = dets[i];
    if (det.cls_id < 0) continue;

    std::vector<cv::Point> poly = ExtractMainContour(det.mask);
    if (poly.size() < 3) {
      poly = BuildFallbackRectPolygon(det, image_w, image_h);
    }
    if (poly.size() < 3) continue;

    ofs << det.cls_id;
    for (size_t p = 0; p < poly.size(); ++p) {
      float nx =
          ClipFloat(static_cast<float>(poly[p].x) / static_cast<float>(image_w), 0.0f, 1.0f);
      float ny =
          ClipFloat(static_cast<float>(poly[p].y) / static_cast<float>(image_h), 0.0f, 1.0f);
      ofs << " " << nx << " " << ny;
    }
    ofs << "\n";
    ++line_count;
  }
  return line_count;
}

class Yolo11Runner {
 public:
  Yolo11Runner()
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

  ~Yolo11Runner() { Release(); }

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

    HB_CHECK_SUCCESS(ParseStrides(FLAGS_strides, decode_strides_), "ParseStrides failed");
    HB_CHECK_SUCCESS(PrepareTensors(), "PrepareTensors failed");

    if (input_count_ < 2) {
      LOGE("YOLO11 NV12 model expects at least 2 input tensors(Y and UV), got {}",
           input_count_);
      return -1;
    }

    input_h_ = input_tensors_[0].properties.validShape.dimensionSize[1];
    input_w_ = input_tensors_[0].properties.validShape.dimensionSize[2];
    if (input_h_ <= 0 || input_w_ <= 0) {
      LOGE("invalid input shape: h={}, w={}", input_h_, input_w_);
      return -1;
    }

    initialized_ = true;
    LOGI("yolo11 init success, model input: {}x{}, outputs: {}, strides={}", input_w_,
         input_h_, output_count_, FLAGS_strides);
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
    HB_CHECK_SUCCESS(PrepareInputData(bgr_image, lb_info, latency),
                     "PrepareInputData failed");
    const LatencyClock::time_point t_pre_end = LatencyClock::now();

    const LatencyClock::time_point t_infer_start = LatencyClock::now();
    HB_CHECK_SUCCESS(RunTask(latency), "RunTask failed");
    const LatencyClock::time_point t_infer_end = LatencyClock::now();

    const LatencyClock::time_point t_post_start = LatencyClock::now();
    HB_CHECK_SUCCESS(DecodeOutputs(lb_info, detections, latency),
                     "DecodeOutputs failed");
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
        LOGI("output[{}] name={}", i, output_name);
      }
    }
    return 0;
  }

  int PrepareInputData(const cv::Mat &bgr_image, LetterBoxInfo &lb_info,
                       StageLatency *latency) {
    std::vector<uint8_t> nv12;
    int width = 0, height = 0;
    const LatencyClock::time_point t_color_start = LatencyClock::now();
    HB_CHECK_SUCCESS(ConvertBgrToNv12(bgr_image, nv12, width, height),
                     "ConvertBgrToNv12 failed");
    const LatencyClock::time_point t_color_end = LatencyClock::now();
    const LatencyClock::time_point t_vp_start = LatencyClock::now();
    HB_CHECK_SUCCESS(PrepareVpNv12(nv12.data(), nv12.data() + width * height, width,
                                   height, lb_info), "PrepareVpNv12 failed");
    const LatencyClock::time_point t_vp_end = LatencyClock::now();
    if (latency != NULL) {
      latency->pre_color_convert_ms = DurationMs(t_color_start, t_color_end);
      latency->pre_resize_ms = DurationMs(t_vp_start, t_vp_end);
    }
    return 0;
  }

  int EnsureVpSourceBuffer(int width, int height) {
    const int stride = width;
    const uint64_t size = static_cast<uint64_t>(stride) * height * 3 / 2;
    if (vp_src_mem_.virAddr != NULL && vp_src_w_ == width && vp_src_h_ == height &&
        vp_src_stride_ == stride && vp_src_mem_.memSize >= size) return 0;
    if (vp_src_mem_.virAddr != NULL) HB_CHECK_SUCCESS(hbUCPFree(&vp_src_mem_), "hbUCPFree VP source failed");
    vp_src_mem_.virAddr = NULL;
    HB_CHECK_SUCCESS(hbUCPMallocCached(&vp_src_mem_, size, 0), "hbUCPMallocCached VP source failed");
    vp_src_w_ = width; vp_src_h_ = height; vp_src_stride_ = stride;
    return 0;
  }

  int PrepareVpNv12(const uint8_t *y_data, const uint8_t *uv_data, int width,
                    int height, LetterBoxInfo &lb_info) {
    if (width <= 0 || height <= 0 || (width % 2) || (height % 2) ||
        input_w_ % 2 || input_h_ % 2) return -1;
    int canvas_w = width, canvas_h = height;
    HB_CHECK_SUCCESS(FindRoiResizeFriendlySourceSize(width, height, input_w_, input_h_,
                                                     canvas_w, canvas_h),
                     "FindRoiResizeFriendlySourceSize failed");
    HB_CHECK_SUCCESS(EnsureVpSourceBuffer(canvas_w, canvas_h), "EnsureVpSourceBuffer failed");
    uint8_t *src_y = reinterpret_cast<uint8_t *>(vp_src_mem_.virAddr);
    uint8_t *src_uv = src_y + vp_src_stride_ * canvas_h;
    memset(src_y, 114, static_cast<size_t>(vp_src_stride_) * canvas_h);
    memset(src_uv, 128, static_cast<size_t>(vp_src_stride_) * canvas_h / 2);
    for (int h = 0; h < height; ++h) memcpy(src_y + h * vp_src_stride_, y_data + h * width, width);
    for (int h = 0; h < height / 2; ++h) memcpy(src_uv + h * vp_src_stride_, uv_data + h * width, width);
    HB_CHECK_SUCCESS(hbUCPMemFlush(&vp_src_mem_, HB_SYS_MEM_CACHE_CLEAN), "flush VP source failed");

    const float scale = std::min(static_cast<float>(input_w_) / canvas_w,
                                 static_cast<float>(input_h_) / canvas_h);
    lb_info.orig_w = width; lb_info.orig_h = height;
    lb_info.input_w = input_w_; lb_info.input_h = input_h_;
    lb_info.scale = lb_info.scale_x = lb_info.scale_y = scale;
    lb_info.tx = (input_w_ - canvas_w * scale) * 0.5f;
    lb_info.ty = (input_h_ - canvas_h * scale) * 0.5f;

    hbVPImage src{HB_VP_IMAGE_FORMAT_NV12, HB_VP_IMAGE_TYPE_U8C1, canvas_w, canvas_h,
                  vp_src_stride_, src_y, vp_src_mem_.phyAddr, src_uv,
                  vp_src_mem_.phyAddr + vp_src_stride_ * canvas_h, vp_src_stride_};
    hbVPImage dst{HB_VP_IMAGE_FORMAT_NV12, HB_VP_IMAGE_TYPE_U8C1, input_w_, input_h_,
                  static_cast<int32_t>(input_tensors_[0].properties.stride[1]),
                  reinterpret_cast<uint8_t *>(input_tensors_[0].sysMem.virAddr),
                  input_tensors_[0].sysMem.phyAddr,
                  reinterpret_cast<uint8_t *>(input_tensors_[1].sysMem.virAddr),
                  input_tensors_[1].sysMem.phyAddr,
                  static_cast<int32_t>(input_tensors_[1].properties.stride[1])};
    hbVPRoi roi{0, 0, canvas_w - 1, canvas_h - 1};
    hbVPRoiResizeParam param{HB_VP_INTER_LINEAR, {114, 128, 128, 0}};
    hbUCPTaskHandle_t task = NULL;
    HB_CHECK_SUCCESS(hbVPRoiResize(&task, &dst, &src, &roi, &param), "hbVPRoiResize failed");
    hbUCPSchedParam sched;
    HB_UCP_INITIALIZE_SCHED_PARAM(&sched);
    sched.backend = HB_UCP_DSP_CORE_0;
    HB_CHECK_SUCCESS(hbUCPSubmitTask(task, &sched), "submit VP task failed");
    HB_CHECK_SUCCESS(hbUCPWaitTaskDone(task, 0), "wait VP task failed");
    HB_CHECK_SUCCESS(hbUCPReleaseTask(task), "release VP task failed");
    HB_CHECK_SUCCESS(hbUCPMemFlush(&input_tensors_[0].sysMem, HB_SYS_MEM_CACHE_INVALIDATE), "invalidate VP Y output failed");
    HB_CHECK_SUCCESS(hbUCPMemFlush(&input_tensors_[1].sysMem, HB_SYS_MEM_CACHE_INVALIDATE), "invalidate VP UV output failed");
    return 0;
  }

  int RunTask(StageLatency *latency) {
    hbUCPTaskHandle_t task_handle = NULL;
    const LatencyClock::time_point t_hbdnn_start = LatencyClock::now();
    HB_CHECK_SUCCESS(
        hbDNNInferV2(&task_handle, output_tensors_.data(), input_tensors_.data(),
                     dnn_handle_),
        "hbDNNInferV2 failed");
    const LatencyClock::time_point t_hbdnn_end = LatencyClock::now();

    hbUCPSchedParam ctrl_param;
    HB_UCP_INITIALIZE_SCHED_PARAM(&ctrl_param);
    ctrl_param.backend = HB_UCP_BPU_CORE_ANY;

    const LatencyClock::time_point t_submit_start = LatencyClock::now();
    int ret = hbUCPSubmitTask(task_handle, &ctrl_param);
    const LatencyClock::time_point t_submit_end = LatencyClock::now();
    if (ret != 0) {
      LOGE("hbUCPSubmitTask failed, error code: {}", ret);
      hbUCPReleaseTask(task_handle);
      return ret;
    }

    const LatencyClock::time_point t_wait_start = LatencyClock::now();
    ret = hbUCPWaitTaskDone(task_handle, 0);
    const LatencyClock::time_point t_wait_end = LatencyClock::now();
    if (ret != 0) {
      LOGE("hbUCPWaitTaskDone failed, error code: {}", ret);
      hbUCPReleaseTask(task_handle);
      return ret;
    }

    const LatencyClock::time_point t_release_start = LatencyClock::now();
    HB_CHECK_SUCCESS(hbUCPReleaseTask(task_handle), "hbUCPReleaseTask failed");
    const LatencyClock::time_point t_release_end = LatencyClock::now();

    const LatencyClock::time_point t_invalidate_start = LatencyClock::now();
    for (int i = 0; i < output_count_; ++i) {
      hbUCPMemFlush(&output_tensors_[i].sysMem, HB_SYS_MEM_CACHE_INVALIDATE);
    }
    const LatencyClock::time_point t_invalidate_end = LatencyClock::now();

    if (latency != NULL) {
      latency->infer_hbdnn_infer_ms = DurationMs(t_hbdnn_start, t_hbdnn_end);
      latency->infer_submit_ms = DurationMs(t_submit_start, t_submit_end);
      latency->infer_wait_ms = DurationMs(t_wait_start, t_wait_end);
      latency->infer_release_ms = DurationMs(t_release_start, t_release_end);
      latency->infer_cache_invalidate_ms =
          DurationMs(t_invalidate_start, t_invalidate_end);
    }
    return 0;
  }

  int DecodeOutputs(const LetterBoxInfo &lb_info, std::vector<Detection> &detections,
                    StageLatency *latency) {
    detections.clear();

    const LatencyClock::time_point t_parse_start = LatencyClock::now();
    std::vector<FeatureMap> feats;
    feats.reserve(static_cast<size_t>(output_count_));
    for (int i = 0; i < output_count_; ++i) {
      FeatureMap fmap;
      if (!TensorToHwcFeature(output_tensors_[i], fmap)) {
        continue;
      }
      feats.push_back(fmap);
    }
    const LatencyClock::time_point t_parse_end = LatencyClock::now();
    if (latency != NULL) {
      latency->post_parse_feature_ms = DurationMs(t_parse_start, t_parse_end);
    }

    if (feats.empty()) {
      LOGE("no valid feature map parsed from model outputs");
      return -1;
    }

    const LatencyClock::time_point t_group_start = LatencyClock::now();
    int proto_idx = -1;
    int proto_max_area = -1;
    for (size_t i = 0; i < feats.size(); ++i) {
      if (feats[i].c != kMaskProtoChannels) continue;
      int area = feats[i].h * feats[i].w;
      if (area > proto_max_area) {
        proto_max_area = area;
        proto_idx = static_cast<int>(i);
      }
    }
    if (proto_idx < 0) {
      LOGE("proto output (HxWx32) was not found in model outputs");
      return -1;
    }
    const FeatureMap &proto = feats[static_cast<size_t>(proto_idx)];

    std::map<std::pair<int, int>, std::vector<FeatureMap> > grouped;
    for (size_t i = 0; i < feats.size(); ++i) {
      if (static_cast<int>(i) == proto_idx) continue;
      std::pair<int, int> key(feats[i].h, feats[i].w);
      grouped[key].push_back(feats[i]);
    }

    std::vector<std::pair<std::pair<int, int>, ScaleHeads> > scale_pairs;
    for (std::map<std::pair<int, int>, std::vector<FeatureMap> >::iterator it =
             grouped.begin();
         it != grouped.end(); ++it) {
      std::vector<FeatureMap> maps = it->second;
      if (maps.size() < 3) continue;

      std::sort(maps.begin(), maps.end(), [](const FeatureMap &a, const FeatureMap &b) {
        return a.c < b.c;
      });

      ScaleHeads sh;
      sh.cls = maps[0];
      sh.has_cls = true;

      for (size_t k = 1; k < maps.size(); ++k) {
        const int c = maps[k].c;
        if (!sh.has_bbox && c % 4 == 0 && c >= 16) {
          sh.bbox = maps[k];
          sh.has_bbox = true;
        } else if (!sh.has_mask && c == kMaskProtoChannels) {
          sh.mask = maps[k];
          sh.has_mask = true;
        }
      }

      if ((!sh.has_bbox || !sh.has_mask) && maps.size() >= 3) {
        // Fallback aligned with python postprocess.
        sh.cls = maps[0];
        sh.mask = maps[1];
        sh.bbox = maps[2];
        sh.has_cls = true;
        sh.has_mask = true;
        sh.has_bbox = true;
      }

      if (!sh.has_cls || !sh.has_bbox || !sh.has_mask) continue;
      if (sh.cls.h != sh.bbox.h || sh.cls.w != sh.bbox.w || sh.cls.h != sh.mask.h ||
          sh.cls.w != sh.mask.w) {
        continue;
      }
      if (sh.bbox.c % 4 != 0) continue;

      scale_pairs.push_back(std::make_pair(it->first, sh));
    }

    if (scale_pairs.empty()) {
      LOGE("no valid cls/bbox/mask head group found");
      return -1;
    }

    std::sort(scale_pairs.begin(), scale_pairs.end(),
              [](const std::pair<std::pair<int, int>, ScaleHeads> &a,
                 const std::pair<std::pair<int, int>, ScaleHeads> &b) {
                return a.first.first * a.first.second >
                       b.first.first * b.first.second;
              });
    const LatencyClock::time_point t_group_end = LatencyClock::now();
    if (latency != NULL) {
      latency->post_group_heads_ms = DurationMs(t_group_start, t_group_end);
    }

    const LatencyClock::time_point t_decode_start = LatencyClock::now();
    std::vector<Candidate> cands;
    for (size_t sid = 0; sid < scale_pairs.size(); ++sid) {
      const ScaleHeads &sh = scale_pairs[sid].second;
      const int h = sh.cls.h;
      const int w = sh.cls.w;
      const int nc = sh.cls.c;
      const int reg_max = sh.bbox.c / 4;
      const int nm = sh.mask.c;

      float stride = 0.0f;
      if (sid < decode_strides_.size()) {
        stride = static_cast<float>(decode_strides_[sid]);
      } else {
        stride = static_cast<float>(lb_info.input_h) / static_cast<float>(h);
      }

      for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
          const float *cls_ptr = &sh.cls.hwc_data[(y * w + x) * nc];
          float best_score = -1.0f;
          int best_cls = -1;
          for (int cid = 0; cid < nc; ++cid) {
            float conf = Sigmoid(cls_ptr[cid]);
            if (conf > best_score) {
              best_score = conf;
              best_cls = cid;
            }
          }
          if (best_cls < 0 || best_score < static_cast<float>(FLAGS_score_threshold)) {
            continue;
          }

          const float *bbox_ptr = &sh.bbox.hwc_data[(y * w + x) * (4 * reg_max)];
          float l = DflExpectedValue(bbox_ptr + 0 * reg_max, reg_max);
          float t = DflExpectedValue(bbox_ptr + 1 * reg_max, reg_max);
          float r = DflExpectedValue(bbox_ptr + 2 * reg_max, reg_max);
          float b = DflExpectedValue(bbox_ptr + 3 * reg_max, reg_max);

          float cx = static_cast<float>(x) + 0.5f;
          float cy = static_cast<float>(y) + 0.5f;

          float x1 = (cx - l) * stride;
          float y1 = (cy - t) * stride;
          float x2 = (cx + r) * stride;
          float y2 = (cy + b) * stride;

          x1 = ClipFloat(x1, 0.0f, static_cast<float>(lb_info.input_w - 1));
          y1 = ClipFloat(y1, 0.0f, static_cast<float>(lb_info.input_h - 1));
          x2 = ClipFloat(x2, 0.0f, static_cast<float>(lb_info.input_w - 1));
          y2 = ClipFloat(y2, 0.0f, static_cast<float>(lb_info.input_h - 1));
          if (x2 <= x1 || y2 <= y1) continue;

          Candidate cand;
          cand.x1 = x1;
          cand.y1 = y1;
          cand.x2 = x2;
          cand.y2 = y2;
          cand.score = best_score;
          cand.cls_id = best_cls;
          cand.coeff.assign(static_cast<size_t>(proto.c), 0.0f);

          const float *mask_ptr = &sh.mask.hwc_data[(y * w + x) * nm];
          int copy_n = std::min(proto.c, nm);
          for (int m = 0; m < copy_n; ++m) {
            cand.coeff[static_cast<size_t>(m)] = mask_ptr[m];
          }
          cands.push_back(cand);
        }
      }
    }
    const LatencyClock::time_point t_decode_end = LatencyClock::now();
    if (latency != NULL) {
      latency->post_decode_candidate_ms = DurationMs(t_decode_start, t_decode_end);
    }

    if (cands.empty()) return 0;

    const LatencyClock::time_point t_nms_start = LatencyClock::now();
    std::vector<int> keep =
        ClassAwareNms(cands, static_cast<float>(FLAGS_nms_threshold), FLAGS_max_detections);
    const LatencyClock::time_point t_nms_end = LatencyClock::now();
    if (latency != NULL) {
      latency->post_nms_ms = DurationMs(t_nms_start, t_nms_end);
    }
    if (keep.empty()) return 0;

    const LatencyClock::time_point t_mask_start = LatencyClock::now();
    const int mh = proto.h;
    const int mw = proto.w;
    const int c = proto.c;
    const int n = static_cast<int>(keep.size());

    cv::Mat coeff_mat(n, c, CV_32F, cv::Scalar(0));
    for (int i = 0; i < n; ++i) {
      const std::vector<float> &coeff = cands[static_cast<size_t>(keep[i])].coeff;
      float *row = coeff_mat.ptr<float>(i);
      for (int k = 0; k < c && k < static_cast<int>(coeff.size()); ++k) {
        row[k] = coeff[static_cast<size_t>(k)];
      }
    }

    cv::Mat proto_mat(mh * mw, c, CV_32F,
                      const_cast<float *>(proto.hwc_data.data()));  // view only
    cv::Mat proto_t;
    cv::transpose(proto_mat, proto_t);  // c x (mh*mw)

    cv::Mat mask_logits = coeff_mat * proto_t;  // n x (mh*mw)

    detections.reserve(static_cast<size_t>(n));
    for (int i = 0; i < n; ++i) {
      const Candidate &cand = cands[static_cast<size_t>(keep[i])];

      cv::Mat logits_2d = mask_logits.row(i).reshape(1, mh);
      cv::Mat mask_sig(mh, mw, CV_32F);
      for (int y = 0; y < mh; ++y) {
        const float *src = logits_2d.ptr<float>(y);
        float *dst = mask_sig.ptr<float>(y);
        for (int x = 0; x < mw; ++x) {
          dst[x] = Sigmoid(src[x]);
        }
      }

      // Crop mask with bbox in proto scale.
      float sx = static_cast<float>(mw) / static_cast<float>(lb_info.input_w);
      float sy = static_cast<float>(mh) / static_cast<float>(lb_info.input_h);
      float mx1 = ClipFloat(cand.x1 * sx, 0.0f, static_cast<float>(mw - 1));
      float my1 = ClipFloat(cand.y1 * sy, 0.0f, static_cast<float>(mh - 1));
      float mx2 = ClipFloat(cand.x2 * sx, 0.0f, static_cast<float>(mw - 1));
      float my2 = ClipFloat(cand.y2 * sy, 0.0f, static_cast<float>(mh - 1));

      for (int y = 0; y < mh; ++y) {
        float *row = mask_sig.ptr<float>(y);
        bool y_keep = (static_cast<float>(y) >= my1 && static_cast<float>(y) < my2);
        if (!y_keep) {
          memset(row, 0, static_cast<size_t>(mw) * sizeof(float));
          continue;
        }
        for (int x = 0; x < mw; ++x) {
          if (!(static_cast<float>(x) >= mx1 && static_cast<float>(x) < mx2)) {
            row[x] = 0.0f;
          }
        }
      }

      cv::Mat mask_input_f;
      cv::resize(mask_sig, mask_input_f, cv::Size(lb_info.input_w, lb_info.input_h), 0, 0,
                 cv::INTER_LINEAR);

      cv::Mat mask_input_u8;
      cv::threshold(mask_input_f, mask_input_u8, FLAGS_mask_threshold, 255.0,
                    cv::THRESH_BINARY);
      mask_input_u8.convertTo(mask_input_u8, CV_8U);

      int roi_x = std::max(0, static_cast<int>(std::round(lb_info.tx)));
      int roi_y = std::max(0, static_cast<int>(std::round(lb_info.ty)));
      int roi_w = std::min(static_cast<int>(std::round(lb_info.orig_w * lb_info.scale_x)),
                           lb_info.input_w - roi_x);
      int roi_h = std::min(static_cast<int>(std::round(lb_info.orig_h * lb_info.scale_y)),
                           lb_info.input_h - roi_y);
      if (roi_w <= 0 || roi_h <= 0) {
        LOGW("invalid roi in mask restore, fallback full input resize");
        roi_x = 0;
        roi_y = 0;
        roi_w = lb_info.input_w;
        roi_h = lb_info.input_h;
      }

      cv::Mat valid_roi = mask_input_u8(cv::Rect(roi_x, roi_y, roi_w, roi_h));
      cv::Mat mask_orig;
      cv::resize(valid_roi, mask_orig, cv::Size(lb_info.orig_w, lb_info.orig_h), 0, 0,
                 cv::INTER_NEAREST);

      Detection det;
      det.x1 = cand.x1;
      det.y1 = cand.y1;
      det.x2 = cand.x2;
      det.y2 = cand.y2;
      ScaleBoxToOriginal(lb_info, det.x1, det.y1, det.x2, det.y2);
      det.score = cand.score;
      det.cls_id = cand.cls_id;
      det.mask = mask_orig;
      detections.push_back(det);
    }
    const LatencyClock::time_point t_mask_end = LatencyClock::now();
    if (latency != NULL) {
      latency->post_mask_ms = DurationMs(t_mask_start, t_mask_end);
    }

    return 0;
  }

  void Release() {
    if (vp_src_mem_.virAddr != NULL) {
      hbUCPFree(&vp_src_mem_);
      vp_src_mem_.virAddr = NULL;
    }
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
    decode_strides_.clear();
    initialized_ = false;
  }

 private:
  hbDNNPackedHandle_t packed_dnn_handle_;
  hbDNNHandle_t dnn_handle_;
  std::vector<hbDNNTensor> input_tensors_;
  std::vector<hbDNNTensor> output_tensors_;
  std::vector<int> decode_strides_;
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

int Warmup(Yolo11Runner &runner, const std::string &image_path, int warmup_count) {
  if (warmup_count <= 0) return 0;
  cv::Mat image = cv::imread(image_path, cv::IMREAD_COLOR);
  if (image.empty()) {
    LOGW("warmup image read failed: {}", image_path);
    return -1;
  }

  LOGI("warmup start, count={}", warmup_count);
  for (int i = 0; i < warmup_count; ++i) {
    std::vector<Detection> dets;
    StageLatency lat;
    int ret = runner.Infer(image, dets, &lat);
    if (ret != 0) {
      LOGW("warmup infer failed at iter={}", i);
      return ret;
    }
  }
  LOGI("warmup done");
  return 0;
}

std::string BuildOutputPath(const std::string &input_image, bool single_static_output) {
  if (single_static_output) return FLAGS_output_image;
  std::string stem = GetStem(input_image);
  std::string out_name = stem + "_result.jpg";
  return JoinPath(FLAGS_output_dir, out_name);
}

int RunLoopInference(Yolo11Runner &runner, const std::vector<std::string> &images,
                     const std::vector<std::string> &class_names) {
  if (images.empty()) {
    LOGE("no image to run");
    return -1;
  }

  const bool single_static_output =
      (images.size() == 1 && FLAGS_image_dir.empty() && FLAGS_loop_count == 1);

  if (FLAGS_save_visualization) {
    if (!single_static_output) {
      HB_CHECK_SUCCESS(EnsureDirExists(FLAGS_output_dir), "EnsureDirExists failed");
    }
  }
  if (FLAGS_save_labels) {
    HB_CHECK_SUCCESS(EnsureDirExists(FLAGS_label_output_dir),
                     "EnsureDirExists label_output_dir failed");
  }

  const bool infinite_loop = (FLAGS_loop_count <= 0);
  int round = 0;
  int processed = 0;
  int failed = 0;
  LatencyAccumulator latency_acc;

  while (infinite_loop || round < FLAGS_loop_count) {
    for (size_t i = 0; i < images.size(); ++i) {
      const std::string &image_path = images[i];
      cv::Mat image = cv::imread(image_path, cv::IMREAD_COLOR);
      if (image.empty()) {
        LOGW("skip unreadable image: {}", image_path);
        ++failed;
        continue;
      }

      std::vector<Detection> detections;
      StageLatency latency;
      int ret = runner.Infer(image, detections, &latency);
      if (ret != 0) {
        LOGW("infer failed on image: {}", image_path);
        ++failed;
        continue;
      }

      ++processed;
      AddLatency(latency_acc, latency);

      if (FLAGS_save_labels) {
        int label_lines =
            SaveYoloSegLabels(image_path, detections, image.cols, image.rows);
        if (label_lines < 0) {
          LOGW("failed to save labels for image: {}", image_path);
        }
      }

      if (FLAGS_save_visualization) {
        cv::Mat vis = image.clone();
        DrawDetections(vis, detections, class_names);

        std::string out_path = BuildOutputPath(image_path, single_static_output);
        if (!cv::imwrite(out_path, vis)) {
          LOGW("failed to write output image: {}", out_path);
        }
      }

      LOGI("round={}, frame={}, image={}, dets={}, latency(ms) p={:.3f} i={:.3f} "
           "post={:.3f} total={:.3f}",
           round + 1, processed, image_path, detections.size(), latency.preprocess_ms,
           latency.infer_ms, latency.postprocess_ms, latency.total_ms);
      if (FLAGS_profile_detail) {
        LOGI("detail(ms) preprocess: resize+letterbox={:.3f}, color={:.3f}, copy={:.3f}, "
             "cache_flush={:.3f}",
             latency.pre_resize_ms, latency.pre_color_convert_ms,
             latency.pre_memcpy_ms, latency.pre_cache_flush_ms);
        LOGI("detail(ms) infer: hbdnn_infer={:.3f}, submit={:.3f}, wait={:.3f}, "
             "release={:.3f}, cache_invalidate={:.3f}",
             latency.infer_hbdnn_infer_ms, latency.infer_submit_ms,
             latency.infer_wait_ms, latency.infer_release_ms,
             latency.infer_cache_invalidate_ms);
        LOGI("detail(ms) post: parse={:.3f}, group={:.3f}, decode={:.3f}, nms={:.3f}, "
             "mask={:.3f}",
             latency.post_parse_feature_ms, latency.post_group_heads_ms,
             latency.post_decode_candidate_ms, latency.post_nms_ms,
             latency.post_mask_ms);
      }

      if (FLAGS_log_every > 0 && (processed % FLAGS_log_every) == 0) {
        LogLatencySummary("loop progress", latency_acc);
      }
    }

    ++round;
    if (FLAGS_loop_sleep_ms > 0) {
      usleep(static_cast<useconds_t>(FLAGS_loop_sleep_ms) * 1000);
    }
  }

  LOGI("loop done. rounds={}, processed={}, failed={}", round, processed, failed);
  LogLatencySummary("loop final", latency_acc);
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

  std::vector<std::string> input_images;
  if (!FLAGS_image_file.empty()) {
    input_images.push_back(FLAGS_image_file);
  }
  if (!FLAGS_image_dir.empty()) {
    std::vector<std::string> dir_images;
    int ret = CollectImages(FLAGS_image_dir, dir_images);
    if (ret != 0) return ret;
    input_images.insert(input_images.end(), dir_images.begin(), dir_images.end());
  }

  if (input_images.empty()) {
    LOGE("no input selected. set --image_file and/or --image_dir");
    return -1;
  }

  std::vector<std::string> class_names;
  LoadClassNames(FLAGS_class_names_file, class_names);

  Yolo11Runner runner;
  int ret = runner.Init(FLAGS_model_file);
  if (ret != 0) return ret;

  if (FLAGS_warmup_count > 0) {
    ret = Warmup(runner, input_images[0], FLAGS_warmup_count);
    if (ret != 0) return ret;
  }

  ret = RunLoopInference(runner, input_images, class_names);
  if (ret != 0) return ret;

  return 0;
}
