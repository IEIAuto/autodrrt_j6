#include "mgr_camera.h"
#include "tztek_log.h"
#include <memory>     // for std::unique_ptr
#include <functional> // for std::bind
#define GDC_MASK  0 // 0b1111000000

using namespace std;

// 构造函数：初始化成员变量并设置初始状态
CCameraMgr::CCameraMgr(int port)
{
    port_ = port;
}

// 析构函数：确保线程资源正确释放
CCameraMgr::~CCameraMgr()
{
    stop(); // 析构时自动停止线程
    if (grab_thread_ && grab_thread_->joinable())
    {
        grab_thread_->join(); // 等待线程结束
    }
}

void CCameraMgr::setRemapTable(const cv::Mat &remap_table)
{
    remap_table_ptr_ = make_shared<cv::Mat>(remap_table);
    tztek_dbg("Remap table set for camera %d", port_);
}

// 相机启动函数：使用智能指针管理线程
int CCameraMgr::start()
{
    if (start_flag_)
    {
        tztek_warn("Camera pipeline %d is already started", port_);
        return -RET_ERR;
    }

    start_flag_ = true;
    grab_thread_ = make_unique<thread>(&CCameraMgr::grabRoutine, this);
    return RET_OK;
}

// 停止相机：新增停止接口
int CCameraMgr::stop()
{
    if (!start_flag_)
        return -RET_ERR;

    int ret = 0;
    start_flag_ = false; // 设置停止标志

    ret = hb_cam_stop(port_);
    if (ret < 0)
    {
        tztek_err("hb_cam_stop failed, pipeid: %d, ret:%d", port_, ret);
        return -RET_ERR;
    }

    ret = hb_vio_stop_pipeline(port_);
    if (ret < 0)
    {
        tztek_err("hb_vio_stop_pipeline failed, pipeid: %d, ret:%d", port_, ret);
        return -RET_ERR;
    }

    return RET_OK;
}

// 取图流程：增加线程安全退出机制和资源释放
void CCameraMgr::grabRoutine()
{
    int ret = RET_OK;
#ifdef SUPPORT_GDC
    ret = TZTEK_GDC_Init(port_, remap_table_ptr_);
    if (ret < 0)
    {
        tztek_err("TZTEK_GDC_Init with remap err");
        return;
    }
#endif
    // 管道启动检查
    ret = hb_vio_start_pipeline(port_);
    if (ret < 0)
    {
        tztek_err("hb_vio_start_pipeline failed, pipeid: %d, ret:%d", port_, ret);
        return; // 启动失败直接退出线程
    }
    // 相机启动检查
    ret = hb_cam_start(port_);
    if (ret < 0)
    {
        tztek_err("hb_cam_start failed, pipeid:%d, ret: %d", port_, ret);
        hb_vio_stop_pipeline(port_); // 错误处理时释放已获取资源
        return;
    }

    while (start_flag_)
    {
        ret = grabImageByPym();
        if (ret < 0)
        {
            tztek_err("grabImage failed, pipeid: %d, ret: %d, retrying...", port_, ret);
            // 可在此处添加重试逻辑或错误计数
            continue;
        }
    }

    stop();
}

int CCameraMgr::grabImageByPym()
{
    pym_buffer_v3_t pym_buf = {}; // 显式值初始化结构体
    int ret = hb_vio_get_data(port_, HB_VIO_PYM_DATA_V3, &pym_buf);
    if (ret < 0)
    {
        tztek_err("hb_vio_get_data failed, pipeid: %d, ret: %d | %s", port_, ret, "ERROR");
        return ret; // 直接返回错误码，避免深层嵌套
    }
    hb_vio_buffer_t dst_buf;
    if ((GDC_MASK >> port_) & 1)
    {
        // prepare input params
        hb_vio_buffer_t src_buf;
        // pym_buf(ds0) ----> src_buf
        src_buf.img_info.buf_index = 0;
        src_buf.img_info.data_type = HB_VIO_PYM_DATA_V3;
        src_buf.img_info.pipeline_id = pym_buf.pym_img_info.pipeline_id;
        src_buf.img_info.planeCount = 2;
        src_buf.img_info.img_format = HB_YUV420SP; // 2
        src_buf.img_info.size[0] = pym_buf.ds_out[0].width * pym_buf.ds_out[0].height;
        src_buf.img_info.size[1] = pym_buf.ds_out[0].width * pym_buf.ds_out[0].height / 2;
        src_buf.img_addr.width = pym_buf.ds_out[0].width;
        src_buf.img_addr.height = pym_buf.ds_out[0].height;
        src_buf.img_addr.stride_size = pym_buf.ds_out[0].stride_size;
        src_buf.img_addr.addr[0] = pym_buf.ds_out[0].addr[0];
        src_buf.img_addr.addr[1] = pym_buf.ds_out[0].addr[1];
        src_buf.img_addr.paddr[0] = pym_buf.ds_out[0].paddr[0];
        src_buf.img_addr.paddr[1] = pym_buf.ds_out[0].paddr[1];

        ret = hb_vio_run_gdc(port_, &src_buf, &dst_buf, 0);
        if (ret)
        {
            tztek_err("hb_vio_run_gdc failed! ret = %d\n", ret);
        }
    }

    // 首次获取时初始化图像参数
    if (!first_flag_)
    {
        first_flag_ = true;
        if ((GDC_MASK >> port_) & 1)
        {
            width_ = dst_buf.img_addr.width;
            height_ = dst_buf.img_addr.height;
        }
        else
        {
            width_ = pym_buf.ds_out[0].width;
            height_ = pym_buf.ds_out[0].height;
        }

#ifdef SUPPORT_RTSPS
        m_pVideoPush = new CVideoPush(port_, width_, height_, 30);
        m_pVideoPush->Init();
#endif
#ifdef SUPPORT_JPEGENC
        m_pCamerajpeg = new CMgrCameraJpegEnc(port_, width_, height_, 75);
        if (m_pCamerajpeg == nullptr)
        {
            tztek_err("creatHandle failed,pipeline:%d", port_);
            return false;
        }
        m_pCamerajpeg->Init();
#endif
    }

    // 更新帧信息
    new_frame_id_ = pym_buf.pym_img_info.frame_id;
    new_frame_ts_ = pym_buf.pym_img_info.tv.tv_sec * 1000000 + pym_buf.pym_img_info.tv.tv_usec;
    diff_time_ = (new_frame_ts_ - old_frame_ts_) / 1000; // 单位ms

    // 日志输出优化：使用统一的时间格式
    const auto &frame_info = pym_buf.pym_img_info;
    const char *status = (new_frame_id_ - old_frame_id_ == 1) ? "OK" : "WARN";
    if (new_frame_id_ - old_frame_id_ == 1)
    {
        tztek_dbg("%ld.%06ld | pipeid:%2d | frame:%5d | size:%4dx%4d | interval:%3ldms | %s",
                  frame_info.tv.tv_sec, frame_info.tv.tv_usec,
                  port_, frame_info.frame_id,
                  width_, height_, diff_time_,
                  status);
    }
    else
    {
        tztek_warn("%ld.%06ld | pipeid:%2d | frame:%5d | size:%4dx%4d | interval:%3ldms | %s",
                   frame_info.tv.tv_sec, frame_info.tv.tv_usec,
                   port_, frame_info.frame_id,
                   width_, height_, diff_time_,
                   status);
    }

#ifdef SUPPORT_RTSPS
    if ((GDC_MASK >> port_) & 1)
    {
        //m_pVideoPush->InputData((unsigned char *)dst_buf.img_addr.addr[0], width_ * height_ * 3 / 2);
        m_pVideoPush->InputData2(dst_buf.img_addr.addr[0],
                            dst_buf.img_addr.addr[1],
                            dst_buf.img_addr.addr[2],
                            dst_buf.img_addr.paddr[0],
                            dst_buf.img_addr.paddr[1],
                            dst_buf.img_addr.paddr[2],
                            width_ * height_ * 3 / 2);
    }
    else
    {
        //m_pVideoPush->InputData((unsigned char *)pym_buf.ds_out[0].addr[0], width_ * height_ * 3 / 2);
        m_pVideoPush->InputData2(pym_buf.ds_out[0].addr[0],
                                 pym_buf.ds_out[0].addr[1],
                                 pym_buf.ds_out[0].addr[2],
                                 pym_buf.ds_out[0].paddr[0],
                                 pym_buf.ds_out[0].paddr[1],
                                 pym_buf.ds_out[0].paddr[2],
                                 width_ * height_ * 3 / 2);
    }
#endif

#ifdef SUPPORT_JPEGENC
    frametime_.tv_sec = pym_buf.pym_img_info.tv.tv_sec;
    frametime_.tv_nsec = pym_buf.pym_img_info.tv.tv_usec * 1000;
    if ((GDC_MASK >> port_) & 1)
    {
        m_pCamerajpeg->Save(port_, frametime_, width_, height_, (unsigned char *)dst_buf.img_addr.addr[0], width_ * height_ * 3 / 2);
    }
    else
    {
        m_pCamerajpeg->Save(port_, frametime_, width_, height_, (unsigned char *)pym_buf.ds_out[0].addr[0], width_ * height_ * 3 / 2);
    }
#endif

#ifdef SUPPORT_GDC
    ret = hb_vio_free_gdcbuf(port_, &dst_buf);
    if (ret < 0)
    {
        tztek_err("gdc buffer free failed, pipeid: %d, ret: %d", port_, ret);
    }
#endif

    // 保存当前帧信息用于下一帧计算
    old_frame_id_ = new_frame_id_;
    old_frame_ts_ = new_frame_ts_;

    // 释放缓冲区并检查错误（释放失败不影响业务逻辑，但需记录）
    ret = hb_vio_free_pymbuf(port_, HB_VIO_PYM_DATA_V3, &pym_buf);
    if (ret < 0)
    {
        tztek_err("pym buffer free failed, pipeid: %d, ret: %d", port_, ret);
    }

    return RET_OK; // 获取数据成功，释放错误不影响上层逻辑
}