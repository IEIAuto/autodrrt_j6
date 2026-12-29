// Copyright (c) [2021-2023] [Horizon Robotics].
//
// You can use this software according to the terms and conditions of
// the Apache v2.0.
// You may obtain a copy of Apache v2.0. at:
//
//     https://www.apache.org/licenses/LICENSE-2.0
//
// THIS SOFTWARE IS PROVIDED ON AN "AS IS" BASIS, WITHOUT WARRANTIES OF
// ANY KIND, EITHER EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO
// NON-INFRINGEMENT, MERCHANTABILITY OR FIT FOR A PARTICULAR PURPOSE.
// See Apache v2.0 for more details.

#ifndef CONVERT_ASSISTANT_ERRNO_H_
#define CONVERT_ASSISTANT_ERRNO_H_

namespace hobot {
namespace convert_assistant {
constexpr int kConvertAsistantErrnoBase = -1000000;

enum ConvertAsistantErrno : int32_t {
  kNoError = 0,

  // -10000xx, common errors
  kErrOpenFileFail = kConvertAsistantErrnoBase - 0,
  kErrInvalidJsonFile = kConvertAsistantErrnoBase - 1,
  kErrEmptyJsonFile = kConvertAsistantErrnoBase - 2,
  kErrJsonNoElement = kConvertAsistantErrnoBase - 3,
  kErrInvalidParam = kConvertAsistantErrnoBase - 4,
  kErrJsonParseFail = kConvertAsistantErrnoBase - 5,
  kErrVariableNull = kConvertAsistantErrnoBase - 6,
  kErrAllocFail = kConvertAsistantErrnoBase - 7,
  kErrCreateObjFail = kConvertAsistantErrnoBase - 8,
  kErrSizeMismatch = kConvertAsistantErrnoBase - 9,
  kErrNotSupport = kConvertAsistantErrnoBase - 10,

  // -10001xx, gdc_stitch_assistant_impl errors
  kErrInvalidStitchMode = kConvertAsistantErrnoBase - 100,
  kErrStitchInitFail = kConvertAsistantErrnoBase - 101,
  kErrGdcPipelineNotSupport = kConvertAsistantErrnoBase - 102,
  kErrHWGdcInitFail = kConvertAsistantErrnoBase - 103,
  kErrMissHWGdcHandler = kConvertAsistantErrnoBase - 104,
  kErrGenIpmImageFail = kConvertAsistantErrnoBase - 105,
  kErrGdcCommonProcessFail = kConvertAsistantErrnoBase - 106,
  kErrStitchingFail = kConvertAsistantErrnoBase - 107,
  
  // -10002xx, hardware_gdc_handler_impl errors
  kErrLoadBinFileFail = kConvertAsistantErrnoBase - 200,
  kErrSetGdcCfgFail = kConvertAsistantErrnoBase - 201,
  kErrGdcRunFail = kConvertAsistantErrnoBase - 202,

  // -10003xx, hardware_stitch_handler errors
  kErrHBVideostitchInitFail = kConvertAsistantErrnoBase - 300,
  kErrHBStitchCalcOutbufSizeFail = kConvertAsistantErrnoBase - 301,
  kErrEmptyStitchLutFile = kConvertAsistantErrnoBase - 302,
  kErrEmptyCgpSize = kConvertAsistantErrnoBase - 303,
  kErrStitchRunFail = kConvertAsistantErrnoBase - 304,

  // -10004xx, software_stitch_handler errors
  kErrStitchSizeMismatch = kConvertAsistantErrnoBase - 400,
  kErrInvalidStitchCamNum = kConvertAsistantErrnoBase - 401,
  kErrStichYFail = kConvertAsistantErrnoBase - 402,
  kErrStitchUVFail = kConvertAsistantErrnoBase - 403,


};

}  // namespace convert_assistant
}  // namespace hobot

#endif  // CONVERT_ASSISTANT_ERRNO_H_
