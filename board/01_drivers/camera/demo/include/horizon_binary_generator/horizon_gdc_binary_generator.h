#pragma once
#include <memory>
#include <string>
#include <vector>

#include "data_structure.h"

namespace hobot {
namespace horizon_gdc_binary_generator {

class HorizonGdcBinaryGeneratorImpl;
class HorizonGdcBinaryGenerator {
 public:
  //---------------------------------------------------------
  /**
   * constructor funciton.
   */
  HorizonGdcBinaryGenerator() = default;
  virtual ~HorizonGdcBinaryGenerator() = default;
  //---------------------------------------------------------
  /**
   * create generator instance by policy, and set its attribute.
   * @param[in] gdc_layout            HbGdcLayout config
   * @param[in] split_cols            numbers of cols that are expected to be
   * split
   * @param[in] split_rows            numbers of rows that are expected to be
   * split
   * @param[in] policy                horizon gdc binary generator mode
   * @param[in] enable_split          enable split piece
   * @return 0 if success
   */
  int32_t Init(const HbGdcLayout gdc_layout, const int32_t split_cols,
               const int32_t split_rows,
               const HorizonGdcBinaryGeneratorPolicy policy,
               bool enable_split = true);
  //---------------------------------------------------------
  /**
   * convert custom remap table to gdc buffers (cols * rols).
   * @param[in] gdc_buffers         user-declared gdc_buffer variable.
   * @param[in] remapx              remap matrix x
   * @param[in] remapy              remap matrix y
   * @param[out] gdc_buffers        filled gdc_buffers.
   * @return generated buffers size, i.e. cols * rols, if success.
   */
  int32_t ConvertByRemapTable(HbGdcBufferVector &gdc_buffers,
                              spHbRemapMatrixInterface remapx,
                              spHbRemapMatrixInterface remapy);
  //---------------------------------------------------------
  /**
   * convert custom file to gdc buffer. one buffer once.
   * @param[in] layout_json         gdc.json file
   * @param[in] gdc_buffer          user-declared gdc_buffer variable
   * @param[out] gdc_buffer         filled gdc_buffer.
   * @return 0 if success
   */
  int32_t ConvertByFile(const std::string &layout_json, HbGdcBuf &gdc_buffer);
  /**
   * Dump internel window_t and gdc_param_t to txt and json file.
   * @param[in] output_folder       output folder, which should create by user.
   * @param[in] file_name           file name.
   * @return 0 if success
   */
  int32_t DumpGdcLayoutFile(const std::string &output_folder,
                            std::string file_name);
  /**
   * Dump internel window_t and gdc_param_t to txt and json file.
   * @param[in] output_folder       output folder, which should create by user.
   * @param[in] file_name           file name.
   * @return 0 if success
   */
  int32_t DumpRemapFile(const std::string &output_folder,
                        std::string file_name);
  /**
   * Dump internel window_t and gdc_param_t to txt and json file.
   * @param[in] output_folder       output folder, which should create by user.
   * @param[in] file_name           file name.
   * @return 0 if success
   */
  int32_t DumpOpenCVRemapFile(const std::string &output_folder,
                              std::string file_name);

  /**
   * Release gdc bin buffer.
   * @param[in] gdc_bin           gdc bin buffer point.
   * user.
   * @return 0 if success
   */
  int32_t ReleaseGdcBuffer(uint32_t *gdc_bin);

 private:
  std::shared_ptr<HorizonGdcBinaryGeneratorImpl> impl_;
};  // HorizonGdcBinaryGenerator

}  // namespace horizon_gdc_binary_generator
}  // namespace hobot