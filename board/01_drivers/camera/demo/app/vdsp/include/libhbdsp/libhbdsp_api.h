/*
 * Copyright (C) 2022 Horizon Robotics
 *
 * This file is licensed under the terms of the GNU General Public
 * License version 2.  This program is licensed "as is" without any
 * warranty of any kind, whether express or implied.
 */

#ifndef LIB_HB_DSP_API_H
#define LIB_HB_DSP_API_H

#include <map>
#define HB_DSP_HB_MEM_MAX_SIZE   (64*1024*1024)
enum libhbdsp_err_code
{
    ID_ERR=-15,
    PHY_ADDR_ERR=-14,			//get phy address fail
    NULL_POINTER=-13,
    DSP_UNAVAILABLE = -12,      //DSP not start
    DSP_RET_NACK = -11,         //DSP return not ack, maybe parameter error
    DSP_CRASH = -10,            //DSP crash
    NOT_INIT   = -9,            //未进行初始化
	NOT_CONFIG = -8,            //未进行参数配置
	ALLOC_FAIL = -7,            //分配物理内存失败
	MSG_TYPE_ILLEGAL = -6,      //消息类型错误
	PARAM_ERR  = -5,            //参数错误
	TIME_OUT   = -4,            //超时
    RPC_SEND_ERR = -3,
    RPC_WAITDONE_ERR=-2,
	RET_OK     = 0,
};
/**
 * @brief get this so's version and dsp version
 *
 * @return:on success return 0; if fail return negative error code
 */
int hb_dsp_get_version(char* buf);
/**
 * @brief
 *
 * @param dsp_id
 * @param priority
 * @return
 */
int hb_dsp_get_delay_time(int dsp_id,int priority);
/**
 * @brief mem_pool init,should be called,and only once
 *
 * @param size:big enough
 * @return 0:success,other fail
 */
int hb_dsp_mem_init(int size);
/**
 * @brief free mem pool
 *
 * @return 0:success,other fail
 */
int hb_dsp_mem_deinit(void);
/**
 * @brief malloc memory
 *
 * @param size
 * @return virual address
 */
uint8_t* hb_dsp_mem_alloc(int size);
/**
 * @brief
 *
 * @param size
 * @param mem_buf
 * @return 0:success,other fail
 */
int hb_dsp_mem_alloc(int size, void *mem_buf);

/**
 * @brief free memory
 *
 * @param addr
 * @return 0:success,other fail
 */
int hb_dsp_mem_free(uint8_t *addr);
//================    sram pool alloc============
/**
 * @brief mem_pool init,should be called,and only once
 *
 * @param size:big enough
 * @return 0:success,other fail
 */
int hb_dsp_mem_sram_init(int size);
/**
 * @brief free mem pool
 *
 * @return 0:success,other fail
 */
int hb_dsp_mem_sram_deinit(void);
/**
 * @brief
 *
 * @param size
 * @param mem_buf
 * @return 0:success,other fail
 */
int hb_dsp_mem_sram_alloc(int size, void *mem_buf);

/**
 * @brief free memory
 *
 * @param addr
 * @return 0:success,other fail
 */
int hb_dsp_mem_sram_free(uint8_t *addr);

//---------------------------------------------------------------------------------------------//
//---------------------------PNC---------------------------------------------------------------//
//---------------------------------------------------------------------------------------------//
#define PHYSICS_ADDR				(1)
#define VIRTUAL_ADDR				(0)

typedef struct
{
    int s32_grid_dim;
    int s32_len_action;
    int s32_horizon;
    float f32_gamma;
    int s32a_actions[9][3];
    int s32a_initial_state[2];
    int dsp_id;  //1-dsp0,2-dsp1
    int priority;
} stru_imitation_param_t;
/**
 * @brief:only support multi process,does not support multi-pthread
 *
 * @return 0:success,other fail
 */
int hb_dsp_pnc_init(void);
/**
 * @brief:only support multi process,does not support multi-pthread
 *
 * @return 0:success,other fail
 */
int hb_dsp_pnc_deinit(void);
/**
 * @brief  set parameters of imitation algorithm, which users need to fill in,
 *         only support multi process,does not support multi-pthread
 *
 * @param pstru_param
 * @return on success return 0; if fail return negative error code
 */
int hb_dsp_imitation_param(stru_imitation_param_t *pstru_param);
/**
 * @brief Markov decision process,only support multi process,does not support multi-pthread
 *
 * @param pf32_src : src
 * @param src_len_byte: src length by byte
 * @param pf32_result: processed result
 * @param src_property: the property of the pf32_src, PHYSICS_ADDR(1) or VIRTUAL_ADDR(0)
 * @param dsp_id:1-dsp0,2-dsp1
 * @param priority:0-255
 * @return on success return 0; if fail return negative error code
 */
int hb_dsp_imitation_proc(float *pf32_src, uint32_t src_len_byte, float **pf32_result, bool src_property, int dsp_id,
                          int priority);

//---------------------------------------------------------------------------------------------//
//---------------------------LIDAR-------------------------------------------------------------//
//---------------------------------------------------------------------------------------------//

#define MAX_LIDAR_NUM		(3)
#define VPOINT_TYPE2		(2)
#define VPOINT_TYPE4		(4)
typedef struct
{
    float kz_scale_;
    float kx_bev_scale_;
    float ky_bev_scale_;
    int kz_height_;
    int out_channel_;
    int ky_bev_length_;
    float kback_border_;
    float kfront_border_;
    float kright_border_;
    float kleft_border_;
    float kbottom_border_;
    float ktop_border_;
    float kx_scale_;
    float ky_scale_;
    int kmax_num_point_;
    int kx_length_;
    int ky_width_;
    int ksample_factor_;
    int kfc_outchannel_;
    float rot_mat_vec_[MAX_LIDAR_NUM][16];
} stru_lidar_pre_config_t;

typedef struct
{
    float kGridSz_;  // grid cell size in meters
    float kRangeXMin_;  // start of range x
    float kRangeYMin_;  // start of range y
    bool kProject2Vcs_;
    bool kClassArgmax_;
    float k2DIouThresh_;
    bool kNms2D_;
    uint16_t kNumClass_;
    uint16_t kPreMaxSize_;
    uint16_t kPostMaxSize_;
    uint16_t kPoolKernel_;
    uint16_t kPoolStride_;
    float kScoreThreshold_;
    float kDownRatio_;
    uint16_t kInputWidth_, kInputHeight_;
    uint16_t kOutputWidth_, kOutputHeight_;
    float kOutputScale_;  //= (float)kOutputWidth_ / (float)kInputWidth_;
    float kOutputShift_;  //= ((float)kOutputHeight_ / kOutputScale_ - (float)(kInputHeight_)) / 2.;
    uint16_t kFeatureMapW_;  //= kInputWidth_/kDownRatio_;
    uint16_t kFeatureMapH_;  //= kInputHeight_/kDownRatio_;
    uint32_t kNumGrid_;  //=  kFeatureMapW_ * kFeatureMapH_;
} stru_lidar_post_config_t;

typedef struct
{
    uint32_t u32_lidar_num;
    uint32_t u32_master_num;
    uint32_t u32_vp_type_flag;
    uint32_t u32a_pc_num[MAX_LIDAR_NUM];
    uint64_t u64_bpu_input_paddr;
    uint64_t u64a_pc_paddr[MAX_LIDAR_NUM];
} stru_lidar_pre_data_to_dsp_t;

typedef struct
{
    int32_t s32a_valid_shape_vec[6][4];
    float f32a_scales_vec[6][8];
    uint64_t u64a_branch_data_paddr[6];
    int32_t u32_branch_data_size;
} stru_lidar_post_data_to_dsp_t;
/**
 * @brief:lidar memory init,only support multi process,does not support multi-pthread
 *
 * @return 0:success,other fail
 */
int hb_dsp_lidar_init(void);
/**
 * @brief:only support multi process,does not support multi-pthread
 *
 * @return 0:success,other fail
 */
int hb_dsp_lidar_deinit(void);
/**
 * @brief:only support multi process,does not support multi-pthread
 *
 * @param pstru_param
 * @return 0:success,other fail
 */
int hb_dsp_lidar_pre_param(stru_lidar_pre_config_t *pstru_param);
/**
 * @brief:only support multi process,does not support multi-pthread
 *
 * @param pstru_param
 * @return 0:success,other fail
 */
int hb_dsp_lidar_post_param(stru_lidar_post_config_t *pstru_param);
/**
 * @brief:only support multi process,does not support multi-pthread,Point cloud data splicing
 *
 * @param lidar_msg
 * @param dst_feature_map_paddr
 * @param master_num
 * @param vp_type_flag
 * @return
 */
int hb_dsp_lidar_pre_proc(std::map<uint64_t, uint32_t> &lidar_msg, void *dst_feature_map_paddr, uint32_t master_num,
                          uint32_t vp_type_flag);
/**
 * @brief:only support multi process,does not support multi-pthread
 *
 * @param psrc
 * @param src_len
 * @param bbox2D_result
 * @param bbox3D_result
 * @return 0:success,other fail
 */
int hb_dsp_lidar_post_proc(void *psrc, size_t src_len, float *bbox2D_result, float *bbox3D_result);

//---------------------------------------------------------------------------------------------//
//---------------------------remap-------------------------------------------------------------//
//---------------------------------------------------------------------------------------------//

typedef struct remap_image_s
{
    uint32_t n;
    uint32_t h;
    uint32_t w;
    uint32_t c;
    uint32_t w_stride;
    uint32_t reserve;
    uint64_t data_buffer;
    remap_image_s(int x) : n(x), h(x), w(x), c(x), w_stride(x), reserve(x), data_buffer(x) {}
} remap_image_t;

typedef struct
{
    uint32_t src_width;
    uint32_t src_height;
    uint32_t dst_width;
    uint32_t dst_height;
    uint32_t block_num;
    uint32_t reserve;
    uint64_t lut_buffer_int;
    uint64_t block_para_buffer;
} remap_lut_t;

typedef struct remap_lut_dsp_s
{
    uint32_t dst_width;
    uint32_t dst_height;
    //uint32_t dstw;
    //uint32_t dsth;
    uint32_t block_nums;
    uint64_t lut_buffer_int;  //存放系数表  起始地址(x,y)，个数为dst_width* dst_height*2。ARM与DSP共享内存
    uint64_t block_addr;
} remap_lut_dsp_t;

typedef struct remap_lut_parm_dsp_s
{
    int instance_id;
    int refresh_flag;
    remap_lut_dsp_t lut_dsp[1];
} remap_lut_parm_dsp_t;

typedef struct srcbox_stu
{
    short x, y, height, width, dheight, dwidth, dx, dy;
} srcbox_t;  //存储idma的原图框起始坐标x,y，分块宽度，高度; 目标分块高度，宽度

/**
 * @brief
 *
 * @param instance_id
 * @param lut
 * @return 0:success,other fail
 */
int32_t hb_dsp_remap_create_lut_api(remap_lut_t *lut);
/**
 * @brief
 *
 * @param instance_id
 * @param src
 * @param dst
 * @return 0:success,other fail
 */
int32_t hb_dsp_remap_process_api(remap_image_t *src, remap_image_t *dst, remap_lut_t *lut, void *send_buf);

//---------------------------------------------------------------------------------------------//
//---------------------------SSM      ---------------------------------------------------------//
//---------------------------------------------------------------------------------------------//
class hb_dsp_grid_param
{
 public:
    void *image;
    void *grid_x;
    void *grid_y;
    void *kernel;
    int width;
    int height;
    int kernel_width;
    int kernel_height;
    int image_num;
    int shift;
    int dsp_id;  //1-dsp0,2-dsp1
    int priority;
    short src_type;  //0-uint8_t,1-int8_t,2-uint16_t,3-int16_t,5-float
    short dst_type;  //0-uint8_t,1-int8_t,2-uint16_t,3-int16_t,5-float
    int dist_res0;
    int dist_res1;
    int prob_res0;
    int prob_res1;
    int mem_flag;  //0--memory from new,1--memory from hb_mem,other--fail
    int dilate_mode;
};
/**
 * @brief
 *
 * @param grid_param
 * @return 0:success,other fail
 */
int hb_dsp_grid_conv_prob_field(hb_dsp_grid_param &grid_param);
/**
 * @brief
 *
 * @param grid_param
 * @return 0:success,other fail
 */
int hb_dsp_grid_conv_pf_L1_norm(hb_dsp_grid_param &grid_param);
/**
 * @brief
 *
 * @param grid_param
 * @return 0:success,other fail
 */
int hb_dsp_grid_conv_L1_norm(hb_dsp_grid_param &grid_param);
/**
 * @brief
 *
 * @param grid_param
 * @return
 */
int hb_dsp_grid_dilate_conv_prob_field(hb_dsp_grid_param &grid_param);
/**
 * @brief
 *
 * @param grid_param
 * @return
 */
int hb_dsp_grid_dilate(hb_dsp_grid_param &grid_param);
class hb_dsp_nn_param
{
 public:
    void *src;
    void *dst;
    void *scale;
    void *score;
    int width;
    int height;
    int channel;
    int dsp_id;  //1-dsp0,2-dsp1
    int priority;
    int mem_flag;  //0--memory from new,1--memory from hb_mem,other--fail
};
/**
 * @brief
 *
 * @param hm
 * @param scale
 * @param dst
 * @param width
 * @param height
 * @param c
 * @return
 */
int hb_dsp_max_pooling(hb_dsp_nn_param &nn_param);
class hb_dsp_dist_param
{
 public:
    void *src;
    void *dst;
    int width;
    int height;
    int image_num;
    int mem_flag;
    int dsp_id;  //1-dsp0,2-dsp1
    int priority;
    int *target_val;
};
/**
 * @brief
 *
 * @param dist_param
 * @return
 */
int hb_dsp_dist(hb_dsp_dist_param &dist_param);
//---------------------------------------------------------------------------------------------//
//---------------------------Free Space -------------------------------------------------------//
//---------------------------------------------------------------------------------------------//
class hb_dsp_free_space_param
{
 public:
    void *last_bev;
    void *curr_bev;
    void *merge;
    void *rt_mat;
    int width;
    int height;
    int channel;  //
    short src_type;  //0-uint8_t,1-int8_t,2-uint16_t,3-int16_t,5-float
    short dst_type;  //0-uint8_t,1-int8_t,2-uint16_t,3-int16_t,5-float
    int dsp_id;  //1-dsp0,2-dsp1
    int priority;
    int mem_flag;  //0--memory from malloc,1--memory from hb_mem,other--fail
    int frame_flag;  //1--first frame,others not
    int warp_flag;//1--only run warpAffine
};
/**
 * @brief fp means free space
 *
 * @param fp_param
 * @return
 */
int hb_dsp_fp_fusion(hb_dsp_free_space_param &fp_param);
/**
 * @brief The detection and segmentation results have large bouncing boundaries.
 *        Use last_bev and curr_bev frame average boundaries.
 *
 * @param fp_param
 * @return
 */
int hb_dsp_fp_grid_proc(hb_dsp_free_space_param &fp_param);
//---------------------------------------------------------------------------------------------//
//---------------------------WARP OFFSET-------------------------------------------------------//
//---------------------------------------------------------------------------------------------//
#define WARP_OFFSET_PIN_HOLE_0  (0) //simple
#define WARP_OFFSET_PIN_HOLE_1  (1) //not sample
#define WARP_OFFSET_FISH_EYE    (2)

#define WARP_OFFSET_NCHW        (0)
#define WARP_OFFSET_NHWC        (1)
typedef struct
{
    float *ipm2feature;
    float *K;
    float *dist;
    float *scale;
    float* range;
    int dist_len_byte;
    int image_num;
    int start_h;
    int start_w;
    int valid_h;
    int valid_w;
    int aligned_h;
    int aligned_w;
    int aligned_c;
    int layout_type;  //0:NCHW   1:NHWC
    int pinhole_fisheye_flag;  //0:pinhole   1:fisheye
    int dsp_id;  //1-dsp0,2-dsp1
    int priority;
    int mem_flag;

} stru_warp_offset_param_t;
/**
 * @brief coordinate transform,from image to bev
 *
 * @param input
 * @param out_buf_vaddr
 * @return 0:success,other fail
 */
int hb_dsp_warp_offset(stru_warp_offset_param_t *input, void *out_buf_vaddr);

//---------------------------------------------------------------------------------------------//
//--------------------------- orb slam-------------------------------------------------------------//
//---------------------------------------------------------------------------------------------//
typedef struct _FAST9Detect
{
    _FAST9Detect()
    {
        dsp_id = 1;
        priority = 0;
        resize_scale = 0;
    }
    int dsp_id; // 1-dsp0,2-dsp1
    int priority;

    uint16_t img_width; // 输入图像尺寸
    uint16_t img_height;
    uint16_t roi_width; // 计算图像的尺寸
    uint16_t roi_height;
    uint16_t img_x_offset; // 起始计算x方向偏移
    uint16_t img_y_offset; // 起始计算y方向偏移

    uint8_t fast9Threshold;      // Input: FAST-9 Threshold to decide corner or not.
    uint8_t level;               // pyramid layers , 1<= level <=3
    uint16_t fast9EdgeThreshold; // number of boundary rows/columns to be excluded for corner computation in each stage of image pyramid
    uint16_t nDesiredKeyPoints;  // number of desired unique keypoints to be detected
    uint16_t descriptorFlag;     // 0: only keypoint calc; 1: only of Angle + BRIEF descriptor calc; 2: all calc
    float scalefactor;           // Range: 1.0 < Downscale factor <= 2.0
    uint16_t resize_scale;       // resize降采样系数/前广前鱼使用
    // 以下为网格化分块参数。请保证按照2的幂调整
    uint16_t tile_width_fast9;       // 分块tile的宽度尺寸
    uint16_t tile_height_fast9;      // 分块tile的高度尺寸
    uint16_t per_grid_point_limit;   // 每个网格内的点数限制
    uint16_t traffic_point_distance; // 网格内2点最小距离
} FAST9Detect;

typedef struct
{
    uint16_t *pX;  // pointer to array of X co-ordinates of Key-points[nKeyPoints]
    uint16_t *pY;  // pointer to array of Y co-ordinates of Key-points[nKeyPoints]
    uint16_t *pAngle;  // pointer to array of ORB Angles[nKeyPoints]
    uint8_t *pLevel;  // pointer to array of level[nKeyPoints]
    uint8_t *pMask;  // pointer to Mask. 256 bits (32 Bytes) each.
    uint8_t *pDescriptor;  // pointer to descriptor array. 256 bits (32 Bytes) each.
    float *pXf;  // pointer to array of float X co-ordinates of Key-points[nKeyPoints]
    float *pYf;  // pointer to array of float Y co-ordinates of Key-points[nKeyPoints]
    float *pDepth;
    uint16_t *pIdx;  // pointer to array of indices of Key-points[nKeyPoints]
} ORBKeyPoints_T;

typedef struct _FindFundamental_parm
{
	int dsp_id;//1-dsp0,2-dsp1
    int priority;
	
	uint32_t nMatchPairs; // matchPair number
	uint16_t ransacIterations; //ransacIterations number
	float inlierErrorThreshold; //
	float triangulationSigma2;
}FindFundamental_parm;

typedef struct {
        float    *pX;        
        float    *pY;
        uint32_t *pIdx;
}TrackingPoints;

typedef struct
{
	float rpy[3]; // 3 numbers used for Calibration 标定每个节点优化变量维度为3，后续其他应用再调整
	float xyz[3];
	int32_t fixed; // 1: fix, 0: unfix
	int32_t nums; // ege number of per node 每个节点对应的边个数

}vertex_rpyxyz_t;

// typedef struct {
// 	int dsp_id;//1-dsp0,2-dsp1
//     int priority;
	
// 	int nOptPoints; //opt Paramter numbers of per node 每个节点优化变量维度
// 	int nnodes;     // node numbers 节点个数
// 	int nResPoints; // error numbers of per node 每个节点残差维度
// 	int nOuterIterations; // OuterIteration numbers
// 	int nInnerIterations; // InnerIteration numbers

// 	vertex_rpyxyz_t vertex_rpyxyz[6]; // 标定6个节点。参数固定还是需要配置，待和算法讨论决定
// }GraphOptimization_Calibration_CTL_T;

#define MAX_NVERTEXS (64)//设置最多支持64组vertex
enum HGO_vertex_type
{
	VertexInverseDepth = 1,
	VertexPointXYZ = 2,
	VertexRPY = 3,
    VertexRPYD = 4,
    VertexRect2D = 5,
	VertexLine2D = 6,
	VertexStripe2D = 7,

    NOvertexTYPE     = 0,
};

enum HGO_edge_type
{
    REPROJETTIONNOPOSE = 1,
    REPROJETTIONXYZNOPOSE = 2,
	REPROJETTION = 3,
	REPROJETTIONXYZ = 4,
	CALIBRATION = 5,
    PLUCKERLINE = 6,
    EdgeRect2D = 7,
	EdgeLine2D = 8,
	EdgeStripe2D = 9,

    NOedgeTYPE     = 0,
};

typedef struct //vertex stu
{
    int nOptPoints; //opt var numbers of per vertex 每个vertex优化变量维度
    int nResPoints; //error numbers of per vertex 各vertex残差维度
    int32_t fixed; // 1: fix, 0: unfix
    int32_t nPoints; // ege number of per node 每个节点对应的边个数
    float rpy[3]; // 3 numbers used for Calibration 标定每个节点优化变量维度为3
    float xyz[3]; //opt var
}calibration_vertex_t;

typedef struct //vertex stu
{
    int nOptPoints; //opt var numbers of per vertex 每个vertex优化变量维度
    int nResPoints; //error numbers of per vertex 各vertex残差维度
    int32_t fixed; // 1: fix, 0: unfix
    int32_t nPoints; // ege number of per node 每个节点对应的边个数
    float inv_depth; //opt var
    float  obsdata_host[3]; //3 observe data
//    float  qdata_host[4]; //4  need Quaternion to Rotation 3X3
}ReprojectionNoPose_t;

typedef struct //vertex stu
{
    int nOptPoints; //opt var numbers of per vertex 每个vertex优化变量维度
    int nResPoints; //error numbers of per vertex 各vertex残差维度
    int32_t fixed; // 1: fix, 0: unfix
    int32_t nPoints; // ege number of per node 每个节点对应的边个数
    float xyz[3]; //opt var
}ReprojectionXYZNoPose_t;

typedef struct //vertex stu
{
    int nOptPoints; //opt var numbers of per vertex 每个vertex优化变量维度
    int nResPoints; //error numbers of per vertex 各vertex残差维度
    int32_t fixed; // 1: fix, 0: unfix
    int32_t nPoints; // ege number of per node 每个节点对应的边个数
    float rpyd[4]; //opt var
}PluckerLineReproject_t;

//road reproject
typedef struct //vertex stu
{
    int nOptPoints; 
    int nResPoints; 
    int32_t fixed; 
    int32_t nPoints; 
    float x[5]; //opt var
}RoadRect_t;

typedef struct //vertex stu
{
    int nOptPoints; 
    int nResPoints; 
    int32_t fixed; 
    int32_t nPoints; 
    float x[2]; //opt var
}RoadLine_t;

typedef struct //vertex stu
{
    int nOptPoints; 
    int nResPoints; 
    int32_t fixed; 
    int32_t nPoints; 
    float x[4]; //opt var
}RoadStripe_t;

typedef struct {
	int dsp_id;//1-dsp0,2-dsp1
	int priority;

    int nVertexs;     // vertex numbers vertex数
    int nOuterIterations; // OuterIteration numbers
    int nInnerIterations; // InnerIteration numbers
    int stepFactor; //factor related to calc step
    int HGO_vertex_type[MAX_NVERTEXS];
    int HGO_edge_type[MAX_NVERTEXS];
    uint32_t rcev_nums;
    uint32_t send_nums;
    uint32_t nbytes;
}CommonGraphOptimization_CTL_T;

/**
 * @brief
 *
 * @param src_adr64
 * @param keyPoints_adr64
 * @param parm
 * @param dst
 * @return
 */
int32_t hb_dsp_orb_slam_api(uint64_t src_adr64, uint64_t keyPoints_adr64, uint8_t *parm, uint64_t dst);
/**
 * @brief
 *
 * @param src_adr64
 * @param parm
 * @param dst
 * @return
 */
int32_t hb_dsp_fundamental_api(uint64_t src_adr64, uint8_t* parm, uint64_t dst);
/**
 * @brief
 *
 * @param src_adr64
 * @param parm
 * @param dst
 * @return
 */
int32_t hb_dsp_graph_optimization_api(uint64_t src_vaddr, uint64_t param_vaddr, uint64_t dst_vaddr, uint32_t src_size, uint32_t param_size, uint32_t dst_size);

//---------------------------------------------------------------------------------------------//
//--------------------------- lane ekf batch correct-------------------------------------------------------------//
//---------------------------------------------------------------------------------------------//
#define Dynampara_DSP  6
#define Measurepara_DSP  1
#define Controlpara_DSP  5
#define ExtraMeasurepara_DSP  2
#define Max_Point_Num_DSP 80   //每条车道线的最大点数

typedef struct tagLane_ekf_dsp {

    //correct input
    int32_t point_size;
    float measurement[Measurepara_DSP * Max_Point_Num_DSP];  //x_eigens
    float extra_measurement[ExtraMeasurepara_DSP * Max_Point_Num_DSP];  //y_eigens

    //KalmanFilter    class KalmanFilterInterface    //主要更新这些
    float state_pre_[Dynampara_DSP];  //predicted state    (x'(k)): x(k)=A*x(k-1)+B*u(k)
    float state_post_[Dynampara_DSP];  //corrected state    (x(k)): x(k)=x'(k)+K(k)*(z(k)-H*x'(k))
    float measurement_noise_cov_[Measurepara_DSP * Measurepara_DSP];  // measurement noise covariance matrix (R)
    float error_cov_pre_[Dynampara_DSP * Dynampara_DSP];  // priori error estimate covariance matrix    // (P'(k)): P'(k)=A*P(k-1)*At + Q)*/
    float gain_[Dynampara_DSP * Measurepara_DSP];  // Kalman gain_ matrix   // (K(k)): K(k)=P'(k)*Ht*inv(H*P'(k)*Ht+R)
    float error_cov_post_[Dynampara_DSP * Dynampara_DSP];  // posteriori err estimate covariance matrix  // (P(k)): P(k)=(I-K(k)*H)*P'(k)

    //clase lane ekf
    int32_t PointSource_;
    int32_t camera_type_;
    uint64_t label_;

    float control_1_0;  //Eigen::MatrixXf control_;      control_(1, 0)赋值    //用于JacobianMeasurementNoise 判断
    float control_3_0;  //control_(3, 0)赋值

    //cam
    float vcsgnd2img_[9];  ///   cams_[PointSource_]->vcsgnd2img_.data  memcpy

    //class ekf
    float jacobian_measurement_[Measurepara_DSP * Dynampara_DSP];
    float jacobian_measurement_noise_[Measurepara_DSP * Measurepara_DSP];

    //label
    int32_t Camera_FISH_EYE;  //Camera::FISH_EYE
    uint64_t Label_Fence;  //ParsingLabel::Label_Fence
    uint64_t Label_TrafficCone;  //ParsingLabel::Label_TrafficCone
    uint64_t BoundSpace_Labels;  //ParsingLabel::BoundSpace_Labels

} Lane_ekf_dsp;
/**
 * @brief
 *
 * @param src
 * @param lane_size
 * @return
 */
int32_t HB_Lane_EKF_BatchCorrect_DSP(Lane_ekf_dsp *src, int32_t lane_size);

//--------------------------- update samples---------------------------
#define MAX_MAP_LINE_NUM  20  //最大地图线
#define MAX_PT_SIZE_NUM   50  //地图线最大点个数

#define MAX_MEAS_LINE_NUM  20  //最大观测线
#define MAX_MEAS_PT_SIZE_NUM   50  //观测线的最大点个数

typedef struct
{
    uint64_t samples_addr;
    int32_t sample_count;
    uint64_t solidlanes_center_addr;
    uint64_t roadedges_center_addr;
    uint64_t meas_data_lat_addr;
    uint64_t set_param_addr;
    uint64_t rpc_info_addr;

    uint32_t send_dsp_cnt;
    uint32_t recv_dsp_cnt;
} Send_Msg_UpdateSamples;

typedef struct tagVector2f_dsp
{
    tagVector2f_dsp()
    {
        data[0] = 0.f;
        data[1] = 0.f;
    }
    float data[2];
} Vector2f_dsp;

// 地图控制点
typedef struct tagVector3f_dsp
{
    tagVector3f_dsp()
    {
        data[0] = 0.f;
        data[1] = 0.f;
        data[2] = 0.f;
    }
    float data[3];
} Vector3f_dsp;

// 预测位姿Center相对粒子sample的位姿变换数组t_sample_center
typedef struct tagMatrix9f_dsp
{
    //tagMatrix9f_dsp() { memset(data, 0.0f, 9 * sizeof(float)); }
    float data[9];
} Matrix3f_dsp;

// 地图线
typedef struct tagMap_PT_info_dsp
{
    tagMap_PT_info_dsp()
    {
        pt_size = 0;
    }
    int32_t pt_size;
    Vector3f_dsp pt_info[MAX_PT_SIZE_NUM];
} Map_PT_info_dsp;

// 地图线集合
typedef struct tagMap_solid_lane_dsp
{
    tagMap_solid_lane_dsp()
    {
        map_lane_size = 0;
    }
    int32_t map_lane_size;
    Map_PT_info_dsp Map_point_info[MAX_MAP_LINE_NUM];
} Map_solid_lane_dsp;

//观测线
typedef struct tagSingle_line_dsp
{
    tagSingle_line_dsp()
    {
        pt_size = 0;
        line_weight = 0.f;
        for (int i = 0; i < MAX_MEAS_PT_SIZE_NUM; i++)
        {
            vcs_weight_lon[i] = 0.f;
            vcs_weight_lon_yaw[i] = 0.f;
        }
    }
    int32_t pt_size;
    Vector2f_dsp pt_info[MAX_MEAS_PT_SIZE_NUM];  // 每根线对应的点
    float vcs_weight_lon[MAX_MEAS_PT_SIZE_NUM];  // vcs下纵向权重
    float vcs_weight_lon_yaw[MAX_MEAS_PT_SIZE_NUM];  // vcs下纵向有利于估计yaw的权重
    float line_weight;  // line的观测权重
} Single_line_dsp;

// 感知特征曲线结构（车道线/路沿）
typedef struct tagMeas_curveline_dsp
{
    tagMeas_curveline_dsp()
    {
        object_num = 0;
    }
    // 点由近及远
    int32_t object_num;
    Single_line_dsp objects[MAX_MEAS_LINE_NUM];
} Meas_curveline_dsp;

// 感知线集合（包含车道线和路沿）
typedef struct
{
    // vcs坐标系下的点
    Meas_curveline_dsp vcs_solid_lanes;
    Meas_curveline_dsp vcs_edges;
} Meas_data_lat_dsp;

// 粒子的分数
typedef struct tagElement_score_dsp
{
    tagElement_score_dsp()
    {
        lane = 0.f;
        edge = 0.f;
        lane_pf = 0.f;
        edge_pf = 0.f;
        lane_yaw_pf = 0.f;
        lane_match_p_num = 0;
        edge_match_p_num = 0;
    }
    float lane;
    float edge;
    float lane_pf;
    float edge_pf;
    float lane_yaw_pf;
    short lane_match_p_num;
    short edge_match_p_num;
} Element_score_dsp;

// 粒子滤波的采样粒子
typedef struct tagSample2D_dsp
{
    tagSample2D_dsp()
    {
        weight = 0.f;
        score = 0.f;
    }
    // 预测位姿到当前粒子的位子转换矩阵数组
    Matrix3f_dsp t_sample_center_9f;
    float weight;
    float score;
    Element_score_dsp ele_score;
} Sample2D_dsp;

// 粒子分数计算的相关控制参数和当前帧车道线/路沿的权重参数
typedef struct tagSetting_param_dsp
{
    tagSetting_param_dsp()
    {
        max_dist_vcs_lat = 0.f;
        max_edge_dist_vcs_lat = 0.f;
        max_roadedge_lat_dist = 0.f;
        weight_lane = 0.f;
        weight_edge = 0.f;
    }
    float max_dist_vcs_lat;
    float max_edge_dist_vcs_lat;
    float max_roadedge_lat_dist;
    float weight_lane;
    float weight_edge;
} Setting_param_dsp;

typedef struct tagRpc_info_dsp
{
    tagRpc_info_dsp()
    {
        time_stamp = 0;
        frame_id = 0;
        dsp0_recv_id = 0;
        dsp0_calc_time = 0;
        dsp1_recv_id = 0;
        dsp1_calc_time = 0;
    }
    uint32_t time_stamp;
    uint32_t frame_id;
    uint32_t dsp0_recv_id;
    uint32_t dsp0_calc_time;  //us
    uint32_t dsp1_recv_id;
    uint32_t dsp1_calc_time;  //us
} Rpc_info_dsp;

/**
 * @brief
 *
 * @param samples_phyaddr
 * @param sample_count
 * @param solidlanes_center_phyaddr
 * @param roadedges_center_phyaddr
 * @param meas_data_lat_phyaddr
 * @param set_param_phyaddr
 * @param frame_info_phyaddr
 * @return
 */
int32_t HB_updateSamplesDSP(uint64_t samples_phyaddr, int32_t sample_count, uint64_t solidlanes_center_phyaddr,
                            uint64_t roadedges_center_phyaddr, uint64_t meas_data_lat_phyaddr,
                            uint64_t set_param_phyaddr, uint64_t frame_info_phyaddr);

typedef enum _graph_opt_strategy_type_e {
  GRAPH_OPT_STRATEGY_LM = 0x0,
  GRAPH_OPT_STRATEGY_DOGLEG = 0x1
} graph_opt_strategy_type_e;

// vertex info
typedef struct _vertex_info_t {
    uint16_t type;         // class id
    uint16_t data_offset;  // get vertex params from
                           // vertices_params_data_array_t ptr by offset
} vertex_info_t;

// vertex info array
typedef struct _vertex_info_array_t {
    vertex_info_t *elem;  // graph vertices
    uint16_t len;         // num of the vertex_info
} vertex_info_array_t;

// array of the vertex params
typedef struct _vertices_params_data_array_t {
    float *data;   // graph vertices params
    uint16_t len;  // num of the data
} vertices_params_data_array_t;

// edge info
typedef struct _edge_info_t {
    uint16_t type;         // class id
    uint16_t data_offset;  // get edge params from edge_data_array ptr by offset
    uint16_t co_vert_idx_ofs;  // get correlate vertices index from edge_vertexs
                               // by offset
    uint16_t info_mat_ofs;  // get infomation matrix and sqrt_infomation matrix
                            // from edge_infomation by offset
    uint16_t loss_func_type;
    float loss_func_delta;
} edge_info_t;

// array of the edge params
typedef struct _edges_params_data_array_t {
    float *data;   // graph edge params
    uint16_t len;  // num of the data
} edges_params_data_array_t;

// array of the edge correlate vertices index
typedef struct _edges_vertices_idx_data_array_t {
    uint16_t *data;  // correlate vertices index
    uint16_t len;    // num of the data
} edges_vertices_idx_data_array_t;

// array of the edge info mat and sqrt_info mat(first is info mat, second is
// sqrt_info mat)
typedef struct _edges_info_mat_data_array_t {
    float *data;   // data of the edge info mat and sqrt_info mat
    uint16_t len;  // num of the data
} edges_info_mat_data_array_t;

// edge info array
typedef struct _edge_info_array_t {
    edge_info_t *elem;  // graph edge
    uint16_t len;       // num of the edge info
} edge_info_array_t;

// graph optimization problem params(graph params)
typedef struct _graph_opt_params_t {
    vertex_info_array_t vertices;  // graph vertices
    edge_info_array_t edges;       // graph edges
    edges_vertices_idx_data_array_t
        edges_vert;          // graph edges correlate vertex index
    uint16_t strategy_type;  // graph opt strategy
    uint16_t iterations;     // graph opt iter count
    int32_t dsp_id;          // 1-dsp0,2-dsp1
} graph_opt_params_t;

// graph optimization problem data
typedef struct _graph_opt_data_t {
    vertices_params_data_array_t verts_param;    // graph opt vertices params
    edges_params_data_array_t edges_param;       // graph opt edge params
    edges_info_mat_data_array_t edges_info_mat;  // graph opt info mat
} graph_opt_data_t;

typedef struct _graph_opt_data_batch_t {
    graph_opt_data_t *data;
    uint16_t batch_size;
    int32_t priority;
} graph_opt_data_batch_t;

typedef enum _loss_func_class_e {
  LOSS_FUNC_CLASS_NONE = 0,
  LOSS_FUNC_CLASS_TRIVAL = 1,
  LOSS_FUNC_CLASS_NUM
} loss_func_class_e;

typedef enum _vertex_class_e {
  VERTEX_CLASS_EXAMPLE = 0,
  VERTEX_CLASS_MOTION = 1,
  VERTEX_CLASS_SIZE_3D = 2,
  VERTEX_CLASS_NUM
} vertex_class_e;

typedef enum _edge_class_e {
  EDGE_CLASS_EXAMPLE = 0,
  EDGE_CLASS_CA_POSITION_MOTION_FUNCTION = 1,
  EDGE_CLASS_CA_VELOCITY_MOTION_FUNCTION = 2,
  EDGE_CLASS_EQUAL_EDGE = 3,
  EDGE_CLASS_FIX_VALUE = 4,
  EDGE_CLASS_INTRINSICS_DISTANCE_H = 5,
  EDGE_CLASS_INTRINSICS_DISTANCE_W = 6,
  EDGE_CLASS_UNARY_EDGE = 7,
  EDGE_CLASS_NUM
} edge_class_e;


int32_t hb_dsp_gen_graph_opt_create(uint64_t &handle,
                                    graph_opt_params_t *param);

int32_t hb_dsp_gen_graph_opt_process(uint64_t handle,
                                     graph_opt_data_batch_t *data);

int32_t hb_dsp_gen_graph_opt_release(uint64_t handle);


//--------------------------- adjust raw ---------------------------
int32_t hb_dsp_adjust_raw(uint64_t src_phyaddr, uint64_t dst_phyaddr, uint32_t width, uint32_t height, int32_t flag);



//--------------------------- distance transform ---------------------------
typedef struct tagDT_CTL_T
{
	int32_t dsp_id; // 1-dsp0,2-dsp1
	int32_t priority;

	uint32_t dt_flag; // 0:formLine, 1:formArea
	uint16_t img_width;
	uint16_t img_height;
	uint8_t target_value;
	uint8_t target_value_2;
	uint8_t border;
	uint8_t reserve;
	float metrics_[2];
} DT_CTL_T;

typedef struct tagMsg_DT_API_T
{
	uint64_t src_phyaddr;
	uint64_t dst_phyaddr;
	DT_CTL_T dtcontrol;
	uint32_t send_dsp_cnt;
	uint32_t recv_dsp_cnt;
	uint32_t reserve;
} Msg_DT_API_T;

int32_t hb_dsp_distance_transform(uint64_t src_virt_addr, uint64_t dst_virt_addr, uint64_t param_virt_addr);

//--------------------------- om_acc ProcessHead ---------------------------
typedef struct _om_acc_head_t {

    _om_acc_head_t()
    {
        align_w = 0;
        align_h = 0;
        align_c = 0;
        dim_w = 0;
        dim_h = 0;
        dim_c = 0;
        total_size = 0;
        slice = 0;
        cls_offset = 0;
        focal_loss = false;
        thr = -1.f;
    }
    int32_t align_w;
    int32_t align_h;
    int32_t align_c;
    int32_t dim_w;
    int32_t dim_h;
    int32_t dim_c;
    int32_t total_size;

    int32_t slice;
    int32_t cls_offset;
    bool focal_loss;
    float thr;

    //int32_t* index_table;
    //uint8_t* channel_index;
}om_acc_head_t;


typedef struct _om_acc_feature_t  {
    uint32_t src_feature_size;
    uint64_t src_feature;   //bpu输出地址    //auto *src_data = feature_data[head_id];

    uint32_t src_scale_size;
    float src_scale[16];
    //auto *src_scale = output_infos[head_id]->shift_scales_.data();

    //float* dst_data;    //softmax 中间Buff
    int32_t feature_type;
    int32_t Lane_Cls_type;   //FeatureType::Lane_Cls

}om_acc_feature_t;


typedef struct _om_acc_select_index_t  {
    uint32_t size;
    int32_t* data;
}om_acc_select_index_t;

typedef struct _om_acc_select_pos_t  {
    uint32_t size;
    int32_t* data;   //xyxy 交织存储  
}om_acc_select_pos_t;

typedef struct _om_acc_select_score_t  {
    uint32_t size;
    float* data;
}om_acc_select_score_t;


typedef struct _om_acc_dsp_data_batch_t {
    uint32_t dsp_core_id;
    int32_t priority;
    uint64_t phy_addr_buff[16];   //dsp phy addr

    om_acc_head_t head_data[2];    //0 lane;  1 roadedge
    om_acc_feature_t feature_data[2];

    uint32_t lane_select_num;
    uint32_t curve_select_num;

    //out buff
    om_acc_select_index_t select_index[2];    //  0 lane;  1 roadedge
    om_acc_select_pos_t select_pos[2];
    om_acc_select_score_t select_score[2];
} om_acc_dsp_data_batch_t;

int32_t hb_dsp_om_acc_processhead(uint64_t param_virt_addr);

//---------------------------traj QuantizeByScaleNCHWInt16 ---------------------------
typedef struct _quantize_dsp_params_t
{
    uint64_t src_float_data;
    uint64_t dst_int_data;
    int32_t src_data_size;
    int32_t dst_int_size;
    int32_t dim_n;
    int32_t dim_c;
    int32_t dim_h;
    int32_t valid_w;
    int32_t align_w;
    float scale;
} quantize_dsp_params_t;

typedef struct _quantize_dsp_ctl_t
{
    _quantize_dsp_ctl_t()
    {
        dsp_id = 1;
        priority = 0;
        send_cnt = 0;
        recv_cnt = 0;
        quantize_num = 0;
    }
    int32_t dsp_id; // 1-dsp0,2-dsp1
    int32_t priority;
    int32_t quantize_num;
    int32_t send_cnt;
    int32_t recv_cnt;
    quantize_dsp_params_t data[6]; // max quantize groups 6
} quantize_dsp_ctl_t;

int32_t hb_dsp_QuantizeByScaleNCHWInt16(uint64_t param_virt_addr);
#endif
