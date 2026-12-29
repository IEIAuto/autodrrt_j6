#ifndef _GDC_INTEGRATION_CONVERT_H_
#define _GDC_INTEGRATION_CONVERT_H_

#include <nlohmann_json/json.hpp>
#include <string>

#include "convert_assistant/gdc_stitch_assistant.h"
// #include "convert_assistant/hb_vio_buffer.h"
#include "../hb_vpm_data_info.h"

namespace hobot {
namespace gdc_stitch_assistant {
class GdcStitchProcessor {
 public:
  /**
   * construct an object used to execute gdc stitch transactions
   *
   * @param[in]  cfg_file         config file
   * @param[in]  process_mode     0:stitch by gdc; 1: stitch by stitch; 2: pure
   * gdc.
   * @param[in]  work_dir         work directory
   * @param[in]  processor_name   the name of the processor
   */
  GdcStitchProcessor(const std::string &cfg_file, uint32_t process_mode,
                     const std::string &work_dir = "",
                     const std::string processor_name = "");
  virtual ~GdcStitchProcessor();
  virtual int Init();
  /**
   * used to process a gdc stitch conversion once
   *
   * @param[in]  vio_buffers  input images
   * @param[out] out          process result
   * @return 0 on success
   */
  virtual int Process(VioBufferList &vio_buffers,
                      std::vector<spWrapVioImage> &out);
  virtual int Process(std::vector<spWrapVioImage> &in,
                      std::vector<spWrapVioImage> &out);
  /**
   * @return number of input images
   */
  virtual uint32_t GetNumOfInput();
  /**
   * @return number of output images
   */
  virtual uint32_t GetNumOfOutput();
  // properties of the processor
  GdcStitchCfg gdc_stitch_cfg_;
  std::string cfg_file_;
  std::string work_dir_;
  std::string processor_name_;
  uint32_t process_mode_;
  std::shared_ptr<GdcStitchAssistant> gdc_stitch_assistant_;
};

class ImageSpliter : public GdcStitchProcessor {
 public:
  /**
   * construct an object used to execute gdc stitch transactions
   *
   * @param[in]  cfg_file         config file
   * @param[in]  process_mode     reserved
   * @param[in]  work_dir         work directory
   * @param[in]  processor_name   the name of the processor
   */
  ImageSpliter(const std::string &cfg_file, uint32_t process_mode,
               const std::string &work_dir = "",
               const std::string processor_name = "");
  /**
   * used to process a split conversion once
   *
   * @param[in]  vio_buffers  input images
   * @param[out] out          process result
   * @return 0 on success
   */
  virtual int Process(VioBufferList &vio_buffers,
                      std::vector<spWrapVioImage> &out);
  uint32_t sub_process_mode_;

 private:
  // number of splits
  uint32_t split_num_{2};
};

/**
 * factory method, construct an GdcStitchProcessor object
 *
 * @param[in]  processor        class name for construction
 * @param[in]  cfg_file         config file
 * @param[in]  process_mode     0:stitch by gdc; 1: stitch by stitch; 2: pure
 * gdc.
 * @param[in]  work_dir         work directory
 * @param[in]  processor_name   the name of the processor
 */
std::shared_ptr<GdcStitchProcessor> CreateProcessor(
    const std::string &processor, const std::string &cfg_file, uint32_t mode,
    const std::string &work_dir = "", const std::string processor_name = "");

class GdcIntegrationConverter {
 public:
  /**
   * construct an GdcIntegrationConverter object
   *
   * @param[in]  cfg_file         config file
   * @param[in]  work_dir         work directory
   */
  GdcIntegrationConverter(const std::string &cfg_file,
                          const std::string &work_dir = "");
  virtual ~GdcIntegrationConverter();
  virtual int Init();
  /**
   * used to process a integration conversion once
   *
   * @param[in]  in           input images
   * @param[out] out          process result
   * @return 0 on success
   */
  virtual int Process(std::vector<VioBufferList> &in,
                      std::vector<spWrapVioImage> &out);
  static nlohmann::json ParseJson(const std::string &json_file);

  std::string global_cfg_file_;
  std::string work_dir_;
  std::map<std::string, std::shared_ptr<GdcStitchProcessor>>
      gdc_stitch_processors_;
  std::vector<std::shared_ptr<GdcStitchProcessor>> gdc_stitch_processor_arr_;
  std::map<std::string, std::string> sel_input_src_arr_;
  std::map<std::string, uint32_t> need_out_put_arr_;
  uint32_t need_out_size_{0};
  uint32_t need_input_size_{0};
  uint32_t sel_def_input_size_{0};
};
}  // namespace gdc_stitch_assistant
}  // namespace hobot

#endif  // _GDC_INTEGRATION_CONVERT_H_