#ifndef __HB_VIO_BUFFER_H__
#define __HB_VIO_BUFFER_H__

#include "hb_vio_interface.h"

#include <stdint.h>
#include <sys/time.h>

#define HB_VIO_BUFFER_MAX_PLANES 3u /**< buffer max plane count   @NO{S09E06C01U} */

/**
 * @enum VIO_DATA_TYPE_S
 * vio data type @NO{S09E06C01U}
 */
typedef enum VIO_DATA_TYPE_S {
	HB_VIO_DATA_TYPE_INVALID = -1,
	HB_VIO_IPU_DS0_DATA = 0,
	HB_VIO_IPU_DS1_DATA,
	HB_VIO_IPU_DS2_DATA,
	HB_VIO_IPU_DS3_DATA,
	HB_VIO_IPU_DS4_DATA,
	HB_VIO_IPU_US_DATA, // 5
	HB_VIO_PYM_FEEDBACK_SRC_DATA, // for debug
	HB_VIO_PYM_DATA, //7
	HB_VIO_SIF_FEEDBACK_SRC_DATA,
	HB_VIO_SIF_RAW_DATA,
	HB_VIO_SIF_YUV_DATA, //10
	HB_VIO_ISP_YUV_DATA, // for debug, a process result for raw feedback
	HB_VIO_GDC_DATA,
	HB_VIO_GDC1_DATA,
	HB_VIO_IARWB_DATA,
	HB_VIO_GDC_FEEDBACK_SRC_DATA, //15
	HB_VIO_GDC1_FEEDBACK_SRC_DATA,
	HB_VIO_PYM_LAYER_DATA,
	HB_VIO_MD_DATA,
	HB_VIO_ISP_RAW_DATA,
	HB_VIO_PYM_COMMON_DATA,
	HB_VIO_PYM_DATA_V2, //21
	HB_VIO_PYM_DATA_V3, //22
	HB_VIO_CIM_FEEDBACK_SRC_DATA, //23
	HB_VIO_CIM_RAW_DATA,
	HB_VIO_CIM_YUV_DATA,
	HB_VIO_CIM_ROI_DATA,
	HB_VIO_EMBED_DATA,
	HB_VIO_EMBED_INFO,
	HB_VIO_DATA_TYPE_MAX
} VIO_DATA_TYPE_E;

/**
 * @enum buffer_state
 * buffer state @NO{S09E06C01U}
 */
typedef enum buffer_state {
	BUFFER_AVAILABLE,
	BUFFER_PROCESS,
	BUFFER_DONE,
	BUFFER_REPROCESS,
	BUFFER_USER,
	BUFFER_INVALID
} buffer_state_e;

/**
 * @struct address_info_s
 * @brief Define the descriptor of address information.
 * @NO{S09E06C01U}
 */
typedef struct address_info_s {
	uint16_t width; /**< buffer width  */
	uint16_t height; /**< buffer height  */
	uint16_t stride_size; /**< buffer stride  */
	char *addr[HB_VIO_BUFFER_MAX_PLANES]; /**< buffer virtual address */
	uint64_t paddr[HB_VIO_BUFFER_MAX_PLANES]; /**< buffer physical address */
	int32_t fd[HB_VIO_BUFFER_MAX_PLANES]; /**< ion buf fd */
} address_info_t;

/**
 * @struct image_info_s
 * @brief Define the descriptor of image information.
 * @NO{S09E06C01U}
 */
typedef struct image_info_s {
	uint16_t sensor_id; /**< sensor id */
	uint32_t pipeline_id; /**< pipeline id */
	uint32_t frame_id; /**< frame id */
	uint64_t time_stamp; /**< HW time stamp */
	struct timeval tv; /**< system time of hal get buf */
	int32_t buf_index; /**< buffer index */
	int32_t img_format; /**< image format */
	int32_t fd[HB_VIO_BUFFER_MAX_PLANES]; /**< ion buf fd */
	uint32_t size[HB_VIO_BUFFER_MAX_PLANES]; /**< buffer size per plane */
	uint32_t planeCount; /**< image plane count */
	uint32_t dynamic_flag; /**< dynamic flag */
	uint32_t water_mark_line; /**< water mark line value */
	VIO_DATA_TYPE_E data_type; /**< buffer data type */
	buffer_state_e state; /**< buffer state */
	uint64_t desc; /**< temp description for isp raw feedback */
	struct timeval trig_tv;/**< system time of lpwm trigger */
} image_info_t;

/*
 * buf type  fd[num]                        size[num]                   addr[num]
 *
 * sif buf : fd[0(raw)]                     size[0(raw)]                addr[0(raw)]
 * sif dol2: fd[0(raw),1(raw)]              size[0(raw),1(raw)]         addr[0(raw),1(raw)]
 * sif dol3: fd[0(raw),1(raw),2(raw)]       size[0(raw),1(raw),2(raw)]  addr[0(raw),1(raw),2(raw)]
 * ipu buf : fd[0(y),1(c)]                  size[0(y),1(c)]             addr[0(y),1(c)]
 * pym buf : fd[0(all channel)]             size[0(all output)]         addr[0(y),1(c)] * 24
 * */

/**
 * @struct hb_vio_buffer_s
 * @brief Define the descriptor of vio buffer
 * @NO{S09E06C01U}
 */
typedef struct hb_vio_buffer_s {
	image_info_t img_info; /**< image information struct */
	address_info_t img_addr; /**< image address information struct */
} hb_vio_buffer_t;

#endif
#endif