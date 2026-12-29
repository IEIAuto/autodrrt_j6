#pragma once
#include "hb_mem_mgr.h"
#include "idu_interface.h"
#include "hb_vio_interface.h"
#include <thread>
#include <iostream>
#include <vector>

class CIDU
{
public:
    CIDU(int nIduid, int nWidth, int nHeight,const char *idu_cfg_file);
    ~CIDU();


    /*******************************************
     *函数名称：DoDisplay
     * 输入参数说明：
     *函数功能：向idu发送数据
     *函数返回值：成功返回0，失败返回-1
     * ******************************************/
    int DoDisplay(unsigned char *ybuffer, unsigned char *uvbuffer);
    int DisableDisplay();

private:
    hb_mem_graphic_buf_t buffer_;
    int nIduid_;    
};