#pragma once
#include "mux_common_type.h"
#include "rtppay.h"
#include "rtsps_server_api.h"
#include "video_encode_api.h"
#include "tztek_log.h"
#include <arpa/inet.h>
#include <thread>
#include <bits/stdc++.h>
#include "hb_media_codec.h"

#define STREAM_TYPE_VIDEO 1
#define RTSPS_LISTEN_PORT 554

typedef struct tagProgressContext
{
    int dwChan;
    void *rtppay_handle;
} ProgressContext;


class CVideoPush
{
public:
    CVideoPush(int dwChan, int dwWidth, int dwHeight, int dwFps);
    ~CVideoPush();
    bool Init();
    bool InputData(unsigned char *buffer, int len);
    bool InputData2(char* addr1, char* addr2, char* addr3,uint64_t paddr1,uint64_t paddr2,uint64_t paddr3,int len);
    friend void CALLBACK videoEncCallBack(unsigned char type, unsigned char *data, int datalen, void *userdata);

public:
    int m_dwHeight;
    int m_dwWidth;
    int m_dwChan;
    int m_dwFps;
    void *m_pEncHandle;
    void *m_pRtpPayHandle;

private:
    media_codec_context_t context_;    
};
