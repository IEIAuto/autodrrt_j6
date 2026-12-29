#ifndef __JPEG_ENC_API_H__
#define __JPEG_ENC_API_H__

#if defined(_WIN32)
#ifndef CALLBACK
#define CALLBACK __stdcall
#endif
#ifdef  JPEGENC_EXPORTS
#define JPEGENC_API extern "C" __declspec(dllexport)
#else
#define JPEGENC_API extern "C" __declspec(dllimport)
#endif
#elif defined (__linux__)
#define JPEGENC_API extern "C"
#ifndef CALLBACK
#define CALLBACK 
#endif
#else
#define JPEGENC_API
#ifndef CALLBACK
#define CALLBACK 
#endif
#endif

typedef enum jpeg_pix_fmt
{
    JPEG_PIX_FMT_TYPE_NV12 = 0,
    JPEG_PIX_FMT_TYPE_YUV420p,
}jpeg_pix_fmt;

typedef struct tagJPEGENC_PARA
{
        int chan;                                    //通道号
        int width;                                      //图像宽度
        int height;                                      //图像高度
        int pix_fmt;                                   //像素格式 0：NV12，1：YUV420p
        int quality;                                   // 质量
}JPEGENC_PARA;

/********************编码数据回调(数据流)***********************/
// n_chan：相机通道
// nWidth：宽
// nHeight：高
// pData：编码后数据
// nDatalen：数据长度
// pUserData：视情况而定
typedef void (*JPEGENC_CALLBACK)(int nChan, int nWidth, int nHeight, unsigned char *pData, int nDatalen, void *pUserData);

/*******************************************
*函数名称：JPEGENC_Init
*函数功能：初始化
*输入参数说明：无
*函数返回值：成功返回：0，失败返回：-1
* ******************************************/
JPEGENC_API int JPEGENC_Init();

/********************************************
 * 函数名称：JPEGENC_Release
 * 函数功能：结束化
 * 输入参数说明：无
 * 函数返回值：成功返回：0，失败返回：-1
 * *******************************************/
JPEGENC_API int  JPEGENC_Release ();

/********************************************
 * 函数名称：JPEGENC_CreateHandle
 * 函数功能：结束化
 * 输入参数说明：para：编码参数
 * 函数返回值：成功返回句柄，失败返回NULL
 * *******************************************/
JPEGENC_API void * CALLBACK JPEGENC_CreateHandle(JPEGENC_PARA *para);

/********************************************
 * 函数名称：JPEGENC_DestroyHandle
 * 函数功能：销毁句柄
 * 输入参数说明：handle：句柄
 * 函数返回值：成功返回：0，失败返回：-1
 * *******************************************/
JPEGENC_API int  CALLBACK JPEGENC_DestroyHandle(void *handle);

/********************************************
 * 函数名称：JPEGENC_SetDataCallback
 * 函数功能：设置编码后数据回调函数
 * 输入参数说明：handle：初始化创建句柄，userdata：视情况而定
 * 函数返回值：成功返回0，失败返回-1
 * *******************************************/
JPEGENC_API int  JPEGENC_SetDataCallBack(void* handle,JPEGENC_CALLBACK callback,void* userdata);

/********************************************
 * 函数名称：JPEGENC_InputData
 * 函数功能：输入流数据
 * 输入参数说明：handle：初始化创建句柄，buffer：数据数组，len：数据长度
 * 函数返回值：成功返回0，失败返回-1
 * *******************************************/
JPEGENC_API int  JPEGENC_InputData(void* handle,unsigned char *buffer, int len);

#endif
