#ifndef __VIDEO_ENC_API_H__
#define __VIDEO_ENC_API_H__

#if defined(_WIN32)
#ifndef CALLBACK
#define CALLBACK __stdcall
#endif
#ifdef  VIDEOENC_EXPORTS
#define VIDEOENC_API extern "C" __declspec(dllexport)
#else
#define VIDEOENC_API extern "C" __declspec(dllimport)
#endif
#elif defined (__linux__)
#define VIDEOENC_API extern "C"
#ifndef CALLBACK
#define CALLBACK 
#endif
#else
#define VIDEOENC_API
#ifndef CALLBACK
#define CALLBACK 
#endif
#endif
#ifndef _BITS_STDINT_UINTN_H
#define _BITS_STDINT_UINTN_H	1

#include <bits/types.h>
#include "hb_vpm_data_info.h"
typedef __uint8_t uint8_t;
typedef __uint16_t uint16_t;
typedef __uint32_t uint32_t;
typedef __uint64_t uint64_t;
typedef __int32_t int32_t;

#endif /* bits/stdint-uintn.h */
#define HB_VIO_BUFFER_MAX_PLANES 3u
typedef enum pix_fmt
{
    PIX_FMT_TYPE_YUV420P = 0,
    PIX_FMT_TYPE_NV12,
    PIX_FMT_TYPE_NV21,
}pix_fmt;

//视频编码帧信息
typedef struct tagVIDEOENC_PARA
{
    int chan;           
    int width;
    int height;
    int pixfmt;
    int frame_rate;
    int bit_rate;
    int gop_preset_idx;
}VIDEOENC_PARA;

/* info :
 * y,uv             2 plane
 * raw              1 plane
 * raw, raw         2 plane(dol2)
 * raw, raw, raw    3 plane(dol3)
 **/

/********************编码数据回调(数据流)***********************/

typedef void (*VIDEOENC_CALLBACK)(unsigned char type,unsigned char *pData, int nDatalen, void *pUserData);

/*******************************************
*函数名称：VIDEOENC_Init
*函数功能：初始化
*输入参数说明：无
*函数返回值：成功返回：0，失败返回：-1
* ******************************************/
VIDEOENC_API int  VIDEOENC_Init();
/********************************************
 * 函数名称：VIDEOENC_SetPara
 * 函数功能：销毁句柄
 * 输入参数说明：codecref：编码返回的句柄
 * 函数返回值：成功返回：0，失败返回：-1
 *  * *******************************************/ 
VIDEOENC_API int  VIDEOENC_SetPara(void* handle,int frame_rate,int bit_rate,int gop_preset_idx);
/********************************************
 * 函数名称：VIDEOENC_Release
 * 函数功能：结束化
 * 输入参数说明：无
 * 函数返回值：成功返回：0，失败返回：-1
 * *******************************************/
VIDEOENC_API int  VIDEOENC_Release ();

/********************************************
 * 函数名称：VIDEOENC_CreateHandle
 * 函数功能：创建句柄
 * 输入参数说明：para：编码参数
 * 函数返回值：成功返回：0，失败返回：-1
 * *******************************************/
VIDEOENC_API void* VIDEOENC_CreateHandle(VIDEOENC_PARA *para); // int chan, int width, int height,int pix_fmt

/********************************************
 * 函数名称：VIDEOENC_DestroyHandle
 * 函数功能：销毁句柄
 * 输入参数说明：handle：句柄
 * 函数返回值：成功返回：0，失败返回：-1
 * *******************************************/
VIDEOENC_API int CALLBACK VIDEOENC_DestroyHandle(void *handle);

/********************************************
 * 函数名称：VIDEOENC_SetDataCallback
 * 函数功能：设置编码后数据回调函数
 * 输入参数说明：handle：初始化创建句柄，userdata：视情况而定
 * 函数返回值：成功返回0，失败返回-1
 * *******************************************/
VIDEOENC_API int  VIDEOENC_SetDataCallBack(void* handle,VIDEOENC_CALLBACK callback,void* userdata);
// VIDEOENC_API int  VIDEOENC_SetPara(VIDEOENC_SETPARA *para);

/********************************************
 * 函数名称：VIDEOENC_InputData
 * 函数功能：输入流数据
 * 输入参数说明：handle：初始化创建句柄，buffer：数据数组，len：数据长度
 * 函数返回值：成功返回0，失败返回-1
 * *******************************************/
VIDEOENC_API int  VIDEOENC_InputData(void* handle,unsigned char *buffer, int len);


/********************************************
 * 函数名称：VIDEOENC_InputData
 * 函数功能：输入流数据
 * 输入参数说明：handle：初始化创建句柄，vio_data：hb_vio_buffer_t 取图数据
 * 函数返回值：成功返回0，失败返回-1
 * *******************************************/
// VIDEOENC_API int VIDEOENC_InputData2(void *handle, pym_buffer_v3_t *vio_data);
VIDEOENC_API int VIDEOENC_InputData2(void *handle,char* addr1, char* addr2, char* addr3,uint64_t paddr1,uint64_t paddr2,uint64_t paddr3,int len);

#endif
