// Copyright (c) 2022 Horizon Robotics.All Rights Reserved.
//
// The material in this file is confidential and contains trade secrets
// of Horizon Robotics Inc. This is proprietary information owned by
// Horizon Robotics Inc. No part of this work may be disclosed,
// reproduced, copied, transmitted, or used in any way for any purpose,
// without the express written permission of Horizon Robotics Inc.

#ifndef __GDC_STITCH_ASSISTANT_H__
#define __GDC_STITCH_ASSISTANT_H__

#include "convert_assistant/wrap_vio_image.h"
#include <functional>
#include <map>
#include <memory>
#include <stdint.h>
#include <vector>
#include <unordered_map>
#include "convert_assistant/gdc_pipeline_cfg.h"
#include "convert_assistant/stitch_cfg.h"

namespace hobot {
namespace gdc_stitch_assistant {
enum GDC_STITCH_PRO_MODE {
  STITCH_BY_GDC = 0,
  STITCH_BY_STITCH = 1,
  PURE_GDC = 2,
  STITCH_BY_STITCH_V2 = 3,
  PURE_STITCH = 4,
};

struct GdcCfgProperties {
  uint32_t pipeline;
  uint32_t gdc_id;
  std::vector<std::string> gdc_cfg_data;
  std::string image_file;
  uint32_t rotation;
  uint32_t priority;
  std::shared_ptr<GdcPipelineProperties> gdc_pipeline_prop;
};

struct GdcStitchCfg {
  std::map<uint32_t, std::shared_ptr<GdcCfgProperties>> gdc_cfg_prop;
  std::string vio_cfg_file;
  std::string stitch_roi;
  std::string stitch_lut;
  std::string thread_pool_name;
  int thread_num;
  uint32_t soft_stitch{0};
  uint32_t stitch_buff_pool_num{0};
  uint32_t stitch_reclaim_tm{0};
  uint32_t stitch_wait_buff_tm{0};
  uint32_t use_mem_pool{0};
};

using AssistantCallback = std::function<void(spWrapVioImage)>;
using VioBufferList = std::map<uint32_t, hb_vio_buffer_t*>;

class GdcStitchAssistantImpl;

class GdcStitchAssistant {
public:
  GdcStitchAssistant(GdcStitchCfg *gdc_stitch_cfg,
                  uint32_t process_mode,
                  AssistantCallback callback = nullptr);
  virtual int32_t Init();
  virtual int32_t Process(VioBufferList &vio_buffers,
                          std::vector<spWrapVioImage> &out);  
  virtual int32_t Process(VioBufferList &vio_buffers,
                          spWrapVioImage &vio_img);              
private:
  std::shared_ptr<GdcStitchAssistantImpl> impl_;
};

int32_t ParseGdcStitchCfgFile(const std::string cfg_file_name,
                          GdcStitchCfg &gdc_stitch_cfg, const std::string& work_dir="");
int32_t ParseStitchCfgFile(const std::string cfg_file_name,
                          StitchConfig &stitch_cfg, const std::string& work_dir="");
} // gdc_stitch_assistant
} // hobot

#endif /*__GDC_STITCH_ASSISTANT_FACTORY_H__*/
