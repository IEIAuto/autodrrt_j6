#pragma once
#include "mux_common_type.h"


#if defined(_WIN32) || defined(_WIN64)
#ifndef CALLBACK
#define CALLBACK __stdcall
#endif
#ifdef  RTPPAY_EXPORTS
#define RTPPAY_API extern "C" __declspec(dllexport)
#else
#define RTPPAY_API extern "C" __declspec(dllimport)
#endif
#elif defined (__linux__)
#define RTPPAY_API extern "C"
#ifndef CALLBACK
#define CALLBACK 
#endif
#else 
#define RTPPAY_API
#ifndef CALLBACK
#define CALLBACK 
#endif
#endif

#ifdef __cplusplus
extern "C" {
#endif

typedef  struct tagRTPPAY_PARAM
{
        unsigned char    byStreamType;                          //流类型
        unsigned char    byVideoPayloadType;              //视频负载类型
        unsigned char    byAudioPayloadType;             //音频负载类型
        unsigned char    byVideoStreamType;              //视频类型,VIDEO_STREAM_TYPE
        unsigned char    byAudioStreamType;              //音频类型
        unsigned int     dwAudioSsrc;
        unsigned int     dwVideoSsrc;
        unsigned int     dwPrivateSsrc;
        unsigned int     dwMtu;                          //mtu大小
        unsigned char    byVideoFps;                     //视频帧率
        unsigned char    byAudioFps;                     //音频帧率
        unsigned char    byPrint;                       
}RTPPAY_PARAM;

typedef  struct tagRTPPAY_PROCESS_PARAM
{
        unsigned char *pInData;                                   //输入数据
        unsigned int       dwInDataLen;                       //输入数据长度 
        unsigned char    byStreamType;                   //流类型，STREAM_TYPE
        unsigned int       dwTimeStampSec;              //秒部分
        unsigned int       dwTimeStampUsec;           //毫秒部分

        /*  输出缓冲区pOutData内数据结构如下图，size为网络序
        0 1 2 3 4 5 6 7 ... 0 1 2 3 4 5 6 7 ... 0 1 2 3 4 5 6 7 ...
        +-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
        |           PACK  0       |  ...............  |           PACK n       | 
        +-------------------+-------------------+-------------------+
        |  size |  data........|  ...............  |  size |  data....... | 
        +-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+ */    
        unsigned char *pOutData;                                //输出数据
        unsigned int       dwOutDataLen;                    //输出数据长度
        unsigned int       dwPacketNum;                    //输出的rtp包个数

}RTPPAY_PROCESS_PARAM;

/**
 * @brief 初始化 RTP 处理模块
 * @return 初始化成功返回 0 或正数，失败返回负数
 */
RTPPAY_API int CALLBACK RTPPAY_Init();

/**
 * @brief 释放 RTP 处理模块占用的资源
 * @return 释放成功返回 0 或正数，失败返回负数
 */
RTPPAY_API int CALLBACK RTPPAY_Release();

/**
 * @brief 根据传入的参数创建一个 RTP 处理句柄
 * @param param 指向 RTPPAY_PARAM 结构体的指针，包含 RTP 处理所需的参数
 * @return 成功返回指向处理句柄的指针，失败返回 NULL
 */
RTPPAY_API void * CALLBACK RTPPAY_CreateHandle(RTPPAY_PARAM *param);

/**
 * @brief 使用指定的句柄对输入数据进行 RTP 处理
 * @param handle 指向 RTP 处理句柄的指针，由 RTPPAY_CreateHandle 函数创建
 * @param param 指向 RTPPAY_PROCESS_PARAM 结构体的指针，包含输入和输出数据的相关信息
 * @return 处理成功返回 0 或正数，失败返回负数
 */
RTPPAY_API int CALLBACK RTPPAY_Process(void *handle, RTPPAY_PROCESS_PARAM *param);

/**
 * @brief 重置指定句柄对应的 RTP 处理实例，使其恢复到初始状态
 * @param handle 指向 RTP 处理句柄的指针，由 RTPPAY_CreateHandle 函数创建
 * @return 重置成功返回 0 或正数，失败返回负数
 */
RTPPAY_API int CALLBACK RTPPAY_Reset(void *handle);

/**
 * @brief 销毁指定句柄对应的 RTP 处理实例，并释放相关资源
 * @param handle 指向 RTP 处理句柄的指针，由 RTPPAY_CreateHandle 函数创建
 * @return 销毁成功返回 0 或正数，失败返回负数
 */
RTPPAY_API int CALLBACK RTPPAY_DestroyHandle(void *handle);

#ifdef __cplusplus
}
#endif
