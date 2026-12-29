// Copyright (c) 2022 Horizon Robotics.All Rights Reserved.
//
// The material in this file is confidential and contains trade secrets
// of Horizon Robotics Inc. This is proprietary information owned by
// Horizon Robotics Inc. No part of this work may be disclosed,
// reproduced, copied, transmitted, or used in any way for any purpose,
// without the express written permission of Horizon Robotics Inc.

#ifndef __WRAP_VIO_IMAGE_H__
#define __WRAP_VIO_IMAGE_H__

#include "hb_mem_mgr.h"
#include "hbmem.h"
#include <assert.h>
#include <fstream>
#include <memory.h>
#include <memory>
#include <opencv2/opencv.hpp>
#include <stdint.h>
#include <string>
#include <utility>
#include <vector>
// #include "convert_assistant/hb_vio_buffer.h"
#include "../hb_vpm_data_info.h"

namespace hobot {
namespace gdc_stitch_assistant {

class WrapVioImageImpl;
class WrapVioImage{
public:
  WrapVioImage();
  virtual ~WrapVioImage();
  virtual hb_vio_buffer_t *GetVioBuffer();
  virtual int32_t AllocVioBuff(uint32_t pipeline, uint16_t height, uint16_t width, int64_t flags,
                               uint32_t format, uint32_t vstride, uint32_t stride);
  virtual int32_t FlushVioBuff();
  virtual int32_t InvalidateVioBuff();

private:
   std::shared_ptr<WrapVioImageImpl> impl_;
};

using spWrapVioImage = std::shared_ptr<WrapVioImage>;
} // gdc_stitch_assistant
} // hobot

#endif /*__WRAP_VIO_IMAGE_H__*/
