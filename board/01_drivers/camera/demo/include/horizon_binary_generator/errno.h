#ifndef HORIZON_GDC_BINARY_GENERATOR_ERRNO_H_
#define HORIZON_GDC_BINARY_GENERATOR_ERRNO_H_

namespace hobot {
namespace horizon_gdc_binary_generator {

constexpr int kHorizonGdcBinaryGeneratorErrnoBase = -100000;

enum ErrorCode {
  kNoError = 0,

  // -1000xx, common errors
  kErrInvalidPolicy = kHorizonGdcBinaryGeneratorErrnoBase - 1,
  kErrInvalidInputWidthHeight = kHorizonGdcBinaryGeneratorErrnoBase - 2,
  kErrInvalidOutputWidthHeight = kHorizonGdcBinaryGeneratorErrnoBase - 3,
  kErrInvalidInputColsRows = kHorizonGdcBinaryGeneratorErrnoBase - 4,
  kErrOutputFolderNotExist = kHorizonGdcBinaryGeneratorErrnoBase - 5,
  kErrOpenFileFail = kHorizonGdcBinaryGeneratorErrnoBase - 6,
  KErrGdcConfigInitError = kHorizonGdcBinaryGeneratorErrnoBase - 7,
  kErrOpenInputConfigFileFail = kHorizonGdcBinaryGeneratorErrnoBase - 8,
  KErrGdcParseJsonFail = kHorizonGdcBinaryGeneratorErrnoBase - 9,
  kErrGdcInitFail = kHorizonGdcBinaryGeneratorErrnoBase - 11,
  kErrGdcCalculateFail = kHorizonGdcBinaryGeneratorErrnoBase - 12,
  kErrGetShapeValid = kHorizonGdcBinaryGeneratorErrnoBase - 13,
  kErrGetElementValid = kHorizonGdcBinaryGeneratorErrnoBase - 14,
  KErrModeSelectVaild = kHorizonGdcBinaryGeneratorErrnoBase - 15,
  kErrInvalidPositonOffset = kHorizonGdcBinaryGeneratorErrnoBase - 16,
  kErrSetElementValid = kHorizonGdcBinaryGeneratorErrnoBase - 17,

  // -10010X, invaild Init() funciton
  kErrInvalidImpl = kHorizonGdcBinaryGeneratorErrnoBase - 100,

  // -10100x, invaild ConvertByRemapTable() funciton
  kErrInvalidGdcBuffersSize = kHorizonGdcBinaryGeneratorErrnoBase - 1000,
  kErrInvalidRowIndex = kHorizonGdcBinaryGeneratorErrnoBase - 1001,
  kErrInvalidColIndex = kHorizonGdcBinaryGeneratorErrnoBase - 1002,
  kErrInvalidElement = kHorizonGdcBinaryGeneratorErrnoBase - 1003,

  // -11000x, file system utils
  kErrCreateFolderFail = kHorizonGdcBinaryGeneratorErrnoBase - 10001,
  kErrDeleteFolderFail = kHorizonGdcBinaryGeneratorErrnoBase - 10002,

};

}  // namespace horizon_gdc_binary_generator
}  // namespace hobot
#endif