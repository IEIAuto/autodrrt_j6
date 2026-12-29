#ifndef STITCH_API_H
#define STITCH_API_H


// #include "convert_assistant/hb_vio_buffer.h"
#include "../hb_vpm_data_info.h"
#include "convert_assistant/stitch_handler.h"
#include "convert_assistant/gdc_stitch_assistant.h"
#include <memory>
#include <vector>

class TZ_Stitch {
public:
    TZ_Stitch();
    ~TZ_Stitch();

    // 初始化函数
    int Init(const std::string& config_path);
    
    // 处理函数
    int Process(void* buffer0, void* buffer1, void* buffer2, void* buffer3);
    
    // 转储函数
    int Dump(const std::string& output_path);

    std::shared_ptr<hobot::gdc_stitch_assistant::WrapVioImage> output_buffer_;

private:
    std::shared_ptr<hobot::gdc_stitch_assistant::StitchHandler> stitch_handler_;
    hobot::gdc_stitch_assistant::StitchConfig stitch_config_;
    std::vector<std::shared_ptr<hobot::gdc_stitch_assistant::WrapVioImage>> input_buffers_;
    
    uint32_t img_index_ = 0;
};

#endif // STITCH_API_H
