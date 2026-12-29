// Copyright (c) 2022 Horizon Robotics.All Rights Reserved.
//
// The material in this file is confidential and contains trade secrets
// of Horizon Robotics Inc. This is proprietary information owned by
// Horizon Robotics Inc. No part of this work may be disclosed,
// reproduced, copied, transmitted, or used in any way for any purpose,
// without the express written permission of Horizon Robotics Inc.

#ifndef __GDC_PIPELINE_CFG_H__
#define __GDC_PIPELINE_CFG_H__

#include <fstream>
#include <map>
#include <memory>
#include <stdint.h>
#include <string>

namespace hobot {
namespace gdc_stitch_assistant {
struct GdcPipelineProperties {
  uint32_t pipeline;
  uint32_t buf_num;
  uint32_t fb_buf_num;
  uint32_t input_height;
  uint32_t input_width;
  uint32_t output_height;
  uint32_t output_width;
  
  uint32_t assign_coordinate;
  uint32_t output_stride;
  uint32_t coordinate_x;
  uint32_t coordinate_y;
  uint32_t coordinate_h;
  uint32_t coordinate_w;
  
  uint32_t buff_pool_num;
  uint32_t reclaim_tm;
  uint32_t wait_buff_tm;
  uint32_t use_mem_pool;
};

class GdcPipelineCfg {
public:
  int32_t Parse(std::string &vio_cfg);
  std::shared_ptr<GdcPipelineProperties> GetByPipelineId(uint32_t pipeline);
  std::map<uint32_t, std::shared_ptr<GdcPipelineProperties>> *GetProperties();

private:
  std::map<uint32_t, std::shared_ptr<GdcPipelineProperties>> gdc_properties_;
};
} // namespace gdc_stitch_assistant
} // namespace hobot

#endif /*__GDC_PIPELINE_CFG_H__*/