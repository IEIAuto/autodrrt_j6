#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#include <unistd.h>
#include <getopt.h>
#include <dirent.h>
#include <signal.h>
#include <sys/ioctl.h>
#include <pthread.h>
#include <sys/stat.h>
#include <sys/mman.h>
#include <limits.h>
#include "tztek_log.h"
#include "gdc_json_parser.h"
#include "hb_vio_interface.h"
#include "utils.h"
#include "hb_mem_mgr.h"
#include <string.h>
#include <math.h>
#include "cJSON.h"
#include "converter_factory.h"
#include <opencv2/opencv.hpp>
#include "horizon_binary_generator/horizon_gdc_binary_generator.h"
#include "horizon_binary_generator/data_structure.h"
#include "horizon_binary_generator/errno.h"

using hobot::horizon_gdc_binary_generator::HbGdcLayout;

#define GDC_BIN_PATH "./tztek_gdc_bin"

/**
 * @brief 
 *
 * 初始化摄像头模块，加载摄像头配置文件。
 *
 * @param j6dev_file 摄像头配置文件的路径
 * @return 如果初始化成功则返回 相机掩码 ，比如返回5，表示Port0和Port2相机使能，失败则返回 -1
 */
int TZTEK_CAM_Init(const char *j6dev_file);

/**
 * @brief 
 *
 * GDC 模块初始化，无需额外加载Bin文件
 * 若传入自定义的 remap 表，则会使用Remap功能，否则使用正常的 GDC 功能。
 *
 * @param pipe_id 相机通道号
 * @param remap_table 若要使用Remap功能传入，若不使用传NULL
 * @return 如果初始化成功则返回 0，失败则返回 -1
 */
int TZTEK_GDC_Init(uint32_t pipe_id, const std::shared_ptr<cv::Mat> remap_table);