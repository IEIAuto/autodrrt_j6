#ifdef SUPPORT_JPEGENC
#include "mgr_camera_jpegenc.h"

void CALLBACK JpegencCallBack(int nChan, int nWidth, int nHeight, unsigned char *pData, int nDatalen, void *pUserData)
{
	CMgrCameraJpegEnc *pOper = (CMgrCameraJpegEnc *)pUserData;
	if (pOper == NULL)
	{
		return;
	}

	string strName;
	{
		std::lock_guard<std::mutex> lock(pOper->m_mutex);
		if (pOper->m_qFileName.empty())
		{
			return;
		}

		strName = pOper->m_qFileName.front();
		pOper->m_qFileName.pop();
	}

#ifdef SUPPORT_ROS2

    struct timespec stTime;
	// 使用 sscanf 从 szPath 中提取值  
    sscanf(strName.c_str(), "demo/pic/%d_%ld%ld.jpg", &nChan, &stTime.tv_sec, &stTime.tv_nsec);
    pOper->m_pRosPublisher->Publisher(stTime, pData, nDatalen);
    rclcpp::spin_some(pOper->m_pRosPublisher); // 这个函数在发布端是必须的,发布消息
#else

	FILE *pf = fopen(strName.c_str(), "w");
	if (pf)
	{
		fwrite(pData, 1, nDatalen, pf);
		fclose(pf);
	}
	else
	{
		tztek_err("open :%s failed\n", strName.c_str());
	}

#endif
}

CMgrCameraJpegEnc::CMgrCameraJpegEnc(int dwChan, int dwWidth, int dwHeight, int dwQuality)
{
	m_dwChan = dwChan;
	m_dwWidth = dwWidth;
	m_dwHeight = dwHeight;
	m_dwQuality = dwQuality;
	m_pEncHandle = NULL;
}

CMgrCameraJpegEnc::~CMgrCameraJpegEnc()
{
}

bool CMgrCameraJpegEnc::createHandle()
{
	JPEGENC_Init();
	JPEGENC_PARA para;
	para.chan = m_dwChan;
	para.width = m_dwWidth;
	para.height = m_dwHeight;
	para.pix_fmt = 1;
	para.quality = 75;

	m_pEncHandle = JPEGENC_CreateHandle(&para);
	if (m_pEncHandle == NULL)
	{
		tztek_err("JPEGENC_CreateHandle failed,chan[%u]\n", m_dwChan);
		return false;
	}
	JPEGENC_SetDataCallBack(m_pEncHandle, JpegencCallBack, this);

#ifdef SUPPORT_ROS2
	char m_szTopic[128];
	snprintf(m_szTopic, sizeof(m_szTopic), "cam%d/compressed", m_dwChan);
	m_pRosPublisher = std::make_shared<CCameraPublisher>(m_szTopic);
#endif

	return true;
}

bool CMgrCameraJpegEnc::Init()
{
	createHandle();
	return true;
}

bool CMgrCameraJpegEnc::Release()
{
	destroyHandle();
	return true;
}

bool CMgrCameraJpegEnc::Save(int nChan, struct timespec stTime, int nWidth, int nHeight, unsigned char *pData, int nDatalen)
{
	if (pData == NULL)
	{
		return false;
	}

	char szPath[512];
	memset(szPath, 0, sizeof(szPath));
	snprintf(szPath, sizeof(szPath), "demo/pic/%d_%010ld%09ld.jpg", nChan, stTime.tv_sec, stTime.tv_nsec);

	std::lock_guard<std::mutex> lock(m_mutex);

	if (JPEGENC_InputData(m_pEncHandle, (unsigned char *)pData, nWidth * nHeight * 3 / 2) < 0)
	{
		tztek_err("JPEGENC_InputData failed\n");
		return false;
	}
	m_qFileName.push(szPath);
	return true;
}

bool CMgrCameraJpegEnc::destroyHandle()
{
	if (m_pEncHandle)
	{
		JPEGENC_DestroyHandle(m_pEncHandle);
		m_pEncHandle = NULL;
	}
	return true;
}
#endif
