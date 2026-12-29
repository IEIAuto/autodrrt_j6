#ifdef SUPPORT_RTSPS
#include "rtsps_push.h"

void CALLBACK videoEncCallBack(unsigned char type, unsigned char *data, int datalen, void *userdata)
{
    CVideoPush *pHandle = (CVideoPush *)userdata;
    if (NULL == pHandle->m_pRtpPayHandle)
    {
        tztek_info( "RtppayHandle is NULL.\n");
        return;
    }

    //rtp封装
    RTPPAY_PROCESS_PARAM stuRtpProcessPara;
	memset(&stuRtpProcessPara, 0, sizeof(stuRtpProcessPara));
	stuRtpProcessPara.pInData = data;
	stuRtpProcessPara.dwInDataLen = datalen;
	stuRtpProcessPara.byStreamType = STREAM_TYPE_VIDEO;
    RTPPAY_Process(pHandle->m_pRtpPayHandle, &stuRtpProcessPara);

    unsigned char *pOut_data = stuRtpProcessPara.pOutData;
    unsigned int current_rtppacket_size = 0;
    int sumsize = 0;

    for (int i = 1; i <= stuRtpProcessPara.dwPacketNum; i++)
    {
        current_rtppacket_size = ntohl(*(int *)pOut_data);

        pOut_data[0] = 0x24;
        pOut_data[1] = 0;
        pOut_data[2] = current_rtppacket_size >> 8;
        pOut_data[3] = current_rtppacket_size & 0xff;

        sumsize += (current_rtppacket_size + 4);
        pOut_data += current_rtppacket_size + 4;
    }

    RTSPServer_SendRealSteam(pHandle->m_dwChan, 0, stuRtpProcessPara.pOutData, stuRtpProcessPara.dwOutDataLen);
    tztek_info( "------------chan:%d,RTSPServer_SendRealSteam-----------\n",pHandle->m_dwChan);
}

CVideoPush::CVideoPush(int dwChan, int dwWidth, int dwHeight, int dwFps)
{
    m_dwChan = dwChan;
    m_dwWidth = dwWidth;
    m_dwHeight = dwHeight;
    m_dwFps = dwFps;
    m_pEncHandle = NULL;
    m_pRtpPayHandle = NULL;   
}

CVideoPush::~CVideoPush()
{
}

bool CVideoPush::Init()
{
    // 推流服务 初始化
    TRtspServerPara struPara;
    memset(&struPara, 0, sizeof(TRtspServerPara));
    struPara.byDbg = 0;
    strncpy(struPara.szUserName, "admin", sizeof(struPara.szUserName));
    strncpy(struPara.szPasswd, "changeme", sizeof(struPara.szPasswd));
    struPara.nServerPort = RTSPS_LISTEN_PORT;
    struPara.nMinPort = 22000;
    struPara.nMaxPort = 23000;
    RTSPServer_Init(&struPara);

    TRtspServerStreamInfo stuStreamInfo;
    stuStreamInfo.byVideoPayload = 96;
    stuStreamInfo.byAudioPayload = 0;
    stuStreamInfo.dwAudioSSrc = 100;
    stuStreamInfo.dwVideoSSrc = 200;
    stuStreamInfo.dwVideoFormat = RTSPS_VIDEO_STREAM_TYPE_H265;
    RTSPServer_SetStreamInfo(m_dwChan, 0, &stuStreamInfo);
    RTSPServer_Start();

    // 封包
    RTPPAY_Init();
    RTPPAY_PARAM param;
    memset(&param, 0, sizeof(RTPPAY_PARAM));
    param.dwMtu = 1400;
    param.byVideoFps = m_dwFps; 
    param.byStreamType = STREAM_TYPE_VIDEO;
    param.byVideoPayloadType = 96;
    param.byVideoStreamType = VIDEO_STREAM_TYPE_H265;
    param.dwAudioSsrc = 100;
    param.dwVideoSsrc = 200; // 200
    param.dwPrivateSsrc = 300;
    m_pRtpPayHandle = RTPPAY_CreateHandle(&param);
    if (NULL == m_pRtpPayHandle)
    {
       tztek_err( "------------rtppay_handle is failed.-------\n");
    }

    // init encoder
    VIDEOENC_Init();
    VIDEOENC_PARA para;
    memset(&para, 0, sizeof(VIDEOENC_PARA));
    para.chan = m_dwChan;
    para.width = m_dwWidth;
    para.height = m_dwHeight;
    para.pixfmt = 1; //0 :MC_PIXEL_FORMAT_NV12 1:MC_PIXEL_FORMAT_YUV420P
    para.bit_rate = 5000;
    para.frame_rate = m_dwFps;
    para.gop_preset_idx = 1;
    m_pEncHandle = VIDEOENC_CreateHandle(&para);
    if (m_pEncHandle == NULL)
    {
        tztek_err( "VIDEOENC_CreateHandle failed,dwChan[%u]", m_dwChan);
        return false;
    }
    ProgressContext stuProgressContext;
    stuProgressContext.dwChan = m_dwChan;
    stuProgressContext.rtppay_handle = m_pRtpPayHandle;
    tztek_info("m_dwChan:%d m_pRtpPayHandle is %p. %d-%d\n",m_dwChan,m_pRtpPayHandle,m_dwWidth,m_dwHeight);
    VIDEOENC_SetDataCallBack(m_pEncHandle, videoEncCallBack, this);

    return true;
}

bool CVideoPush::InputData(unsigned char *buffer, int len)
{
    if (VIDEOENC_InputData(m_pEncHandle, buffer,len) < 0)
    {
        tztek_err( "VIDEOENC_InputData failed, dwChan[%u]\n", m_dwChan);
        return false;
    }

    return true;
}

bool CVideoPush::InputData2(char *addr1, char *addr2, char *addr3, uint64_t paddr1, uint64_t paddr2, uint64_t paddr3, int len)
{
    if (VIDEOENC_InputData2(m_pEncHandle, addr1, addr2, addr3, paddr1, paddr2, paddr3, len) < 0)
    {
        tztek_err("VIDEOENC_InputData2 failed, dwChan[%u]\n", m_dwChan);
        return false;
    }

    return true;
}
#endif