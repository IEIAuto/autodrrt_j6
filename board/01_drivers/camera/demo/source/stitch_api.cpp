#ifdef SUPPORT_STITCH 
#include <execinfo.h>
#include <iostream>
#include <signal.h>
#include <unistd.h>
#include "hb_vpm_data_info.h"
#include "convert_assistant/stitch_handler.h"
#include "convert_assistant/gdc_stitch_assistant.h"
#include "convert_assistant/gdc_utils.h"
#include "tztek_log.h"
#include "convert_assistant/stitch_api.h"
#define ALIGN_SIZE_UP(a, size) ((a + size - 1) & (~(size - 1)))
#define ALIGN_SIZE_UP32(d) ALIGN_SIZE_UP(d, 32)
#define ALIGN_SIZE_UP16(d) ALIGN_SIZE_UP(d, 16)

using namespace hobot::gdc_stitch_assistant;


TZ_Stitch::TZ_Stitch() {
    // 初始化内存模块
    if (hb_mem_module_open()) {
        tztek_err("hb_mem_module_open failed\n");
    }
}

TZ_Stitch::~TZ_Stitch() {
    hb_mem_module_close();
}

int TZ_Stitch::Init(const std::string& config_path) {
    // 解析配置文件
    int ret = ParseStitchCfgFile(config_path, stitch_config_);
    if (ret < 0) {
        tztek_err("ParseGdcStitchCfgFile %s failed\n", config_path.c_str());
        return -1;
    }

    // 创建StitchHandler
    stitch_handler_ = std::make_shared<hobot::gdc_stitch_assistant::StitchHandler>(
        hobot::gdc_stitch_assistant::STITCH_HANDLER_TYPE::HARDWARE_STITCH);
    
    if (!stitch_handler_ || stitch_handler_->Init(&stitch_config_)) {
        tztek_err("StitchHandler init failed\n");
        return -1;
    }

    // 预分配输入缓冲区
    input_buffers_.resize(stitch_config_.input_vec.size());
    for (size_t i = 0; i < stitch_config_.input_vec.size(); ++i) {
        auto& cfg = stitch_config_.input_vec[i];
        input_buffers_[i] = std::make_shared<hobot::gdc_stitch_assistant::WrapVioImage>();
        input_buffers_[i]->AllocVioBuff(
            i,
            cfg.height,
            cfg.width,
            HB_MEM_USAGE_PRIV_HEAP_DMA | HB_MEM_USAGE_CPU_READ_OFTEN |
            HB_MEM_USAGE_CPU_WRITE_OFTEN | HB_MEM_USAGE_MAP_INITIALIZED,
            MEM_PIX_FMT_NV12,
            ALIGN_SIZE_UP32(cfg.height),
            ALIGN_SIZE_UP32(cfg.width)
        );
        tztek_info("AllocVioBuff[%ld] alloc successed!! %d-%d\n", i,cfg.width,cfg.height);
    }

    return 0;
}

int savefile(char *filename, char *srcBuf, uint32_t size)
{
    FILE *pf = fopen(filename, "w");
    if (pf)
    {
        fwrite(srcBuf, 1, size, pf);
        fclose(pf);
    }
    else
    {
        tztek_err("open :%s failed\n", filename);
        return -1;
    }

    tztek_info("filedump(%s, size(%d) is successed!!\n", filename, size);
	return 0;
}


int TZ_Stitch::Process(void* buffer0, void* buffer1, void* buffer2, void* buffer3) {
    // 将外部buffer拷贝到预分配内存
    void* buffers[] = {buffer0, buffer1, buffer2, buffer3};
    for (size_t i = 0; i < input_buffers_.size(); ++i) {
        auto vio_buf = input_buffers_[i]->GetVioBuffer();
        size_t data_size = vio_buf->img_addr.width * vio_buf->img_addr.height * 3 / 2;
        // char filename[256];
        // snprintf(filename, sizeof(filename), "output_l%d.yuv",i);
        // savefile(filename,(char*)buffers[i],data_size);
        // tztek_info("buffers[i]:%p,data_size:%ld,%d-%d\n",buffers[i], data_size,vio_buf->img_addr.width,vio_buf->img_addr.height);
        parse_yuv_from_buffer(buffers[i],vio_buf->img_addr.width,vio_buf->img_addr.height, vio_buf->img_addr.addr[0],vio_buf->img_addr.addr[1]);
        input_buffers_[i]->FlushVioBuff();
    }

    // 执行拼接
    std::vector<std::shared_ptr<hobot::gdc_stitch_assistant::WrapVioImage>> inputs;
    for (auto& buf : input_buffers_) {
        inputs.push_back(buf);
    }

    int ret = stitch_handler_->Stitching(inputs, output_buffer_);
    if (ret) {
        tztek_err("Stitching failed\n");
        return -1;
    }else{
        tztek_crit("Stitching successed!!\n");
    }

    return 0;
}

int TZ_Stitch::Dump(const std::string& output_path) {
    if (!output_buffer_) {
        tztek_err("No output buffer available\n");
        return -1;
    }

    char filename[256];
    snprintf(filename, sizeof(filename), "%s/output_%dx%d_%d.yuv",
             output_path.c_str(),
             output_buffer_->GetVioBuffer()->img_addr.width,
             output_buffer_->GetVioBuffer()->img_addr.height,
             img_index_++);

    output_buffer_->InvalidateVioBuff();
    dump_img_to_file(filename, output_buffer_->GetVioBuffer());
    return 0;
}
#endif