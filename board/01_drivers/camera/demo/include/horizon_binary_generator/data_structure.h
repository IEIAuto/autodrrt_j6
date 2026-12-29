#pragma once
#include <cstdint>
#include <memory>
#include <vector>

#include "errno.h"

namespace hobot {
namespace horizon_gdc_binary_generator {

enum HorizonGdcBinaryGeneratorPolicy {
  G_POLICY_ADAPTIVE = 0,  // require (real_h, real_w) -> (real_h + 1, real_w +
                          // 1), fill one col and one row by generator.
  G_POLICY_RAW            // require (real_h + 1, real_w + 1) -> no fill.
};

class HbRemapMatrixInterface {
 public:
  virtual int32_t GetElement(const int32_t &row_index, const int32_t &col_index,
                             float &element) = 0;
  virtual int32_t GetShape(int32_t &width, int32_t &height) = 0;

  virtual int32_t SetElement(const int32_t &row_index, const int32_t &col_index,
                             float &element) = 0;

  virtual int32_t Release() = 0;
};

class HbRemapMatrix : public HbRemapMatrixInterface {
 public:
  // meta initial allocate memory
  HbRemapMatrix(int row, int col) {
    meta.resize(row, std::vector<float>(col, 0.0));
  }

  int32_t GetShape(int32_t &width, int32_t &height) override {
    height = meta.size();
    if (meta.size() == 0) {
      return kErrGetShapeValid;
    }
    width = meta[0].size();
    return kNoError;
  }

  //  get element value according to the row index and col index
  int32_t GetElement(const int32_t &row_index, const int32_t &col_index,
                     float &element) override {
    if (row_index >= meta.size() || row_index < 0) {
      return kErrInvalidRowIndex;
    }
    if (col_index >= meta[0].size() || col_index < 0) {
      return kErrInvalidColIndex;
    }
    element = meta[row_index][col_index];
    return kNoError;
  }
  // assign value to a two-dimentional array
  int32_t SetElement(const int32_t &row_index, const int32_t &col_index,
                     float &element) {
    if (row_index >= meta.size() || col_index >= meta[0].size()) {
      return kErrSetElementValid;
    }
    meta[row_index][col_index] = element;
    return kNoError;
  }

  // relsease meta
  int32_t Release() {
    meta.clear();
    meta.resize(0);
    return 0;
  }

 private:
  std::vector<std::vector<float>> meta;
};

struct HbGdcLayout {
  // input image buffer size
  int32_t input_width;   // param_t in.w
  int32_t input_height;  // param_t in.h

  // gdc transform roi size
  int32_t roi_x{0};    // window_t input_roi_r.x
  int32_t roi_y{0};    // window_t input_roi_r.y
  int32_t roi_width;   // window_t input_roi_r.w
  int32_t roi_height;  // window_t input_roi_r.h

  // position of gdc output buffer
  int32_t position_x{0};    // window_t out_r.x
  int32_t position_y{0};    // window_t out_r.y
  int32_t position_width;   // window_t out_r.w
  int32_t position_height;  // window_t out_r.h

  // gdc output buffer size
  int32_t output_width;   // param_t out.w
  int32_t output_height;  // param_t out.h
};

struct HbGdcBuf {
  uint32_t *gdc_bin{NULL};
  uint32_t size{0};
};

using spHbRemapMatrixInterface = std::shared_ptr<HbRemapMatrixInterface>;
using HbGdcBufferVector = std::vector<HbGdcBuf>;

}  // namespace horizon_gdc_binary_generator
}  // namespace hobot