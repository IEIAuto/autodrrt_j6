// Copyright (c) 2022 Horizon Robotics.All Rights Reserved.
//
// The material in this file is confidential and contains trade secrets
// of Horizon Robotics Inc. This is proprietary information owned by
// Horizon Robotics Inc. No part of this work may be disclosed,
// reproduced, copied, transmitted, or used in any way for any purpose,
// without the express written permission of Horizon Robotics Inc.

#ifndef __STITCH_CFG_H__
#define __STITCH_CFG_H__

#include <stdint.h>

#include <fstream>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace hobot {
namespace gdc_stitch_assistant {

struct StitchInput {
  uint32_t width;
  uint32_t height;
  std::string image_file;
};

struct StitchConfig {
  std::vector<StitchInput> input_vec;
  uint32_t buff_pool_num{0};
  uint32_t reclaim_tm{0};
  uint32_t wait_buff_tm{0};
  uint32_t use_mem_pool{0};
  uint32_t soft_stitch{0};
  std::string stitch_roi_file{""};
  std::string stitch_lut_file{""};
};
}  // namespace gdc_stitch_assistant
}  // namespace hobot

#endif /*__STITCH_CFG_H__*/