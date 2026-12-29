#ifndef LEOPARD_PARS_WR_HEADER
#define LEOPARD_PARS_WR_HEADER

#include <iostream>
#include <fstream>
#include <vector>
#include <cstring>
#include <unistd.h>
#include <fcntl.h>
#include <sys/ioctl.h>
#include <linux/i2c.h>
#include <linux/i2c-dev.h>
#include <stdexcept>
#include <cstdint>
#include <sstream>
#include <string>
#include "tztek_log.h"
#include "hb_camera_data_info.h"

#define RET_FAIL -1
#define RET_OK 0
#define RETRY_COUNT 3
#define ISP_VERIFY 0
#define ISP_FLASH 1

/* Nand size:256KB , sector size:4kB ,page size:256Byte */
#define NAND_SIZE           (512 * 1024)        /*  512kB */
#define PAGE_SIZE           (256)               /* 256Byte */
#define SECTOR_SIZE         (4096)              /* 4KB */
#define MAX_ISP_LEN         (508 * 1024)        /*  508 KB, page idPdx = 0 ~ 2031 */
#define MAX_CAL_LEN         (4 * 1024)          /*  48 KB, page idPdx = 2032 ~ 2047 */
#define ISP_START_PAGE      (0)
#define CAL_START_PAGE      (2032)
#define ERASE_STROBE_PAGE   (SECTOR_SIZE / PAGE_SIZE)
#define MAX_LEO_SER_LEN     (SECTOR_SIZE)          /*  4 KB , the last sector, start page idPdx = 2032 ~ 2048 */
#define LEOSER_START_PAGE   (2032)
#define CALIBRATION_START_PAGE   (2032)
#define CAL_LEN_PAGE        (16)                /* 2032 ~ 2047 */

#define SF_PAGE_SIZE  0x100
#define BURST_SIZE (32)

struct CalibrationData {
	unsigned char *buf;
	unsigned int len;
};

// 获取对应猎豹相机内参并打印内参数据
int leopard_get_sensor_parameter(uint8_t isp_addr, sensor_intrinsic_parameter_t *sip);

#endif
