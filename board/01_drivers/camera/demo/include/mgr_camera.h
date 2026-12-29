#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <unistd.h>
#include <fcntl.h>
#include <getopt.h>
#include <signal.h>
#include <sys/stat.h>
#include <dirent.h>
#include <thread>
#include <queue>
#include <mutex>
#include <iostream>
#include <vector>
#include <fstream>
#include <sys/time.h>
#include <sys/types.h>
#include "hb_vpm_data_info.h"
#include "hb_vin_data_info.h"
#include "hb_vio_interface.h"
#include "cJSON.h"
#include "hb_mem_mgr.h"
#include "hb_gdc_cfg.h"
//#include "gdc_json_parser.h"
#include "mgr_camera_jpegenc.h"
#include "rtsps_push.h"

#include "tz_cam_interface.h"

using hobot::horizon_gdc_binary_generator::HbGdcLayout; 

class CCameraMgr
{
public:
    explicit CCameraMgr(int port);
    ~CCameraMgr();
    int start();
    int stop();
    void setRemapTable(const cv::Mat& remap_table); // 设置重映射表

protected:
    void grabRoutine();
    int grabImageByPym();
    int grabImageByGdc();

private:
    int old_frame_id_{0};
    int new_frame_id_{0};
    int old_frame_ts_{0};
    int new_frame_ts_{0};
    int width_{0};
    int height_{0};

    long diff_time_{0};

    bool start_flag_{false};
    bool first_flag_{false};
    bool bFirstFlag_{false};

#ifdef SUPPORT_RTSPS
    CVideoPush *m_pVideoPush{nullptr};
#endif
#ifdef SUPPORT_JPEGENC
    timespec frametime_;
    CMgrCameraJpegEnc *m_pCamerajpeg{nullptr}; // jpeg编码器
#endif
    unique_ptr<thread> grab_thread_;
    shared_ptr<cv::Mat> remap_table_ptr_ {nullptr};
    int port_;
    
};
