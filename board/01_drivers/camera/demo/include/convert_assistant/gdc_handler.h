// Copyright (c) 2022 Horizon Robotics.All Rights Reserved.
//
// The material in this file is confidential and contains trade secrets
// of Horizon Robotics Inc. This is proprietary information owned by
// Horizon Robotics Inc. No part of this work may be disclosed,
// reproduced, copied, transmitted, or used in any way for any purpose,
// without the express written permission of Horizon Robotics Inc.

#ifndef __GDC_HANDLER_H__
#define __GDC_HANDLER_H__

#include "convert_assistant/wrap_vio_image.h"
#include "gdc_pipeline_cfg.h"
#include "hb_mem_mgr.h"
#include "hbmem.h"
#include <memory>
#include <stdint.h>
#include <string>
// #include "convert_assistant/hb_vio_buffer.h"
#include "../hb_vpm_data_info.h"

namespace hobot {
namespace gdc_stitch_assistant {
class HardwareGdcHandlerImpl;

class GdcHandler {
public:
  GdcHandler(uint32_t pipeline);
  virtual int32_t Init(std::vector<std::string> &gdc_bin_file,
           std::shared_ptr<GdcPipelineProperties> gdc_pro, uint32_t gdc_id = 0);
  virtual int32_t GenIpmImage(hb_vio_buffer_t *src_buf, spWrapVioImage &out,
                  int32_t rotation = 0);

  virtual int32_t AllocGdcBuffer(spWrapVioImage &out);

private:
  std::shared_ptr<HardwareGdcHandlerImpl> impl_;
};
} // gdc_stitch_assistant
} // hobot

#endif /*__GDC_HANDLER_H__*/
