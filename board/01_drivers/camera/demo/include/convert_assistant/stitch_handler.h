// Copyright (c) 2022 Horizon Robotics.All Rights Reserved.
//
// The material in this file is confidential and contains trade secrets
// of Horizon Robotics Inc. This is proprietary information owned by
// Horizon Robotics Inc. No part of this work may be disclosed,
// reproduced, copied, transmitted, or used in any way for any purpose,
// without the express written permission of Horizon Robotics Inc.

#ifndef __STITCH_HANDLER_H__
#define __STITCH_HANDLER_H__

#include "convert_assistant/wrap_vio_image.h"
#include "gdc_pipeline_cfg.h"
#include "hb_mem_mgr.h"
#include "hbmem.h"   
#include <memory> 
#include <stdint.h>
#include <string> 
// #include "convert_assistant/hb_vio_buffer.h"
#include "../hb_vpm_data_info.h"
#include "convert_assistant/gdc_stitch_assistant.h"

namespace hobot {
namespace gdc_stitch_assistant {
class StitchHandlerImpl;

enum STITCH_HANDLER_TYPE {
  HARDWARE_STITCH = 0,
  SOFTWARE_STITCH = 1,
};

class StitchHandler {
public:
  StitchHandler(STITCH_HANDLER_TYPE type);
  virtual int32_t Init(const std::string &stitch_roi_file,
                   const std::string &stitch_lut_file);
  virtual int32_t Init(StitchConfig* stitch_cfg);
  virtual int32_t UpdateStitchLut(const std::string &stitch_lut_file);
  virtual int32_t Stitching(const std::vector<spWrapVioImage> &inputs,
                        spWrapVioImage &out);
  virtual int32_t AllocStitchBuffer(spWrapVioImage &out);

private:
  std::shared_ptr<StitchHandlerImpl> impl_;
};
} // gdc_stitch_assistant
} // hobot

#endif /*__STITCH_HANDLER_H__*/
