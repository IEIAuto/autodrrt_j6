#ifdef SUPPORT_IDU
#include <string.h>
#include <stdio.h>
#include <sys/time.h>
#include <map>
#include <thread>
#include <mutex>
#include <iostream>
#include "tztek_log.h"
#include "../include/tztek_idu.h"

CIDU::CIDU(int nIduid, int nWidth, int nHeight, const char *idu_cfg_file)
{
    int ret = 0;
    ret = hb_disp_init_dev_cfg(nIduid, idu_cfg_file);
    if (ret < 0)
    {
        tztek_err("nIduid :%d idu_cfg_file :%s, Failed to hb_disp_init_dev_cfg.\n", nIduid, idu_cfg_file);
        return ;
    }
    ret = hb_disp_start_id(nIduid);
    if (ret < 0)
    {
        hb_disp_close();
        tztek_err(" Failed to start system display.\n");
        return ;
    }
    /* 关闭不需要的显示图层*/
    ret = hb_disp_layer_off_id(1, nIduid);
    if (ret < 0)
    {
        hb_disp_close();
        tztek_err(" Failed to turn off graphic layer. 1 \n");
        return ;
    }
    ret = hb_disp_layer_on_id(0, nIduid);
    if (ret < 0)
    {
        hb_disp_close();
        tztek_err(" Failed to turn off graphic layer. 1 \n");
        return ;
    }
    ret = hb_disp_layer_off_id(2, nIduid);
    if (ret < 0)
    {
        hb_disp_close();
        tztek_err(" Failed to turn off graphic layer. 1 \n");
        return ;
    }
    ret = hb_disp_layer_off_id(3, nIduid);
    if (ret < 0)
    {
        hb_disp_close();
        tztek_err(" Failed to turn off graphic layer. 1 \n");
        return ;
    }

    int64_t alloc_flags = 0;
    alloc_flags = HB_MEM_USAGE_MAP_INITIALIZED | HB_MEM_USAGE_PRIV_HEAP_2_RESERVERD | HB_MEM_USAGE_CPU_READ_OFTEN |
                  HB_MEM_USAGE_CPU_WRITE_OFTEN | HB_MEM_USAGE_HW_DISPLAY | HB_MEM_USAGE_GRAPHIC_CONTIGUOUS_BUF;
    hb_mem_module_open();

    memset(&buffer_, 0, sizeof(hb_mem_graphic_buf_t));
    // 申请内存
    ret = hb_mem_alloc_graph_buf(nWidth, nHeight, 8, alloc_flags, 0, 0, &buffer_);
    if (ret < 0)
    {
        tztek_err("hb_mem_alloc_graph_buf ret %d failed \n", ret);
    }
    nIduid_ = nIduid;
    // 检测图像大小与idu配置通道是否一致
    ret = hb_disp_check_video_bufaddr_valid_id(12 * nWidth * nHeight, 0, nIduid_);
    if (ret)
    {
        tztek_err("hb_disp_check_video_bufaddr_valid_id failed\n");
    }

    tztek_info(" nIduid :%d  EnableDisplay .\n", nIduid_);
}

CIDU::~CIDU()
{
}

int read_yuv420sp_file(const char *filename, uint8_t *addr0, uint8_t *addr1, uint32_t y_size, uint32_t order)
{
    if (filename == NULL || addr0 == NULL || y_size == 0)
    {
        tztek_err("ERR(%s):null param.\n", __func__);
        return -1;
    }

    FILE *Fd = NULL;
    Fd = fopen(filename, "r");

    if (Fd == NULL)
    {
        tztek_err("ERR(%s):open(%s) fail\n", __func__, filename);
        return -1;
    }

    if (fread(addr0, 1, y_size, Fd) != y_size)
    {
        tztek_err("read bin(%s) to addr fail #1\n", filename);
        fclose(Fd);
        return -1;
    }

    if (fread(addr1, 1, y_size / 2, Fd) != y_size / 2)
    {
        tztek_err("read bin(%s) to addr fail #2\n", filename);
        fclose(Fd);
        return -1;
    }

    fflush(Fd);

    if (Fd)
        fclose(Fd);

    tztek_err("(%s):file read(%s), size(%d)\n", __func__, filename, y_size);
    return 0;
}

// void InputDataThread()
// {

//     ret = read_yuv420sp_file("./1080p.yuv", buffer.virt_addr[0], buffer.virt_addr[1], buffer.size[0], 0);
//     if (ret < 0)
//     {
//         tztek_err("read_yuv420sp_file failed\n");
//     }

//     while (1)
//     {
//         usleep(33 * 1000);
//         DoDisplay(buffer.virt_addr[0], buffer.virt_addr[1]);
//     }
// }

int CIDU::DisableDisplay()
{
    hb_disp_stop();
    hb_disp_close();
    tztek_info(" DisableDisplay\n");
    return 0;
}

int CIDU::DoDisplay(unsigned char *ybuffer, unsigned char *uvbuffer)
{
    int ret = 0;
    /* display */
    ret = hb_disp_set_video_bufaddr_id(nIduid_, 0, ybuffer, uvbuffer);

    if (ret != 0)
    {
        tztek_err("hb_disp_set_video_bufaddr_id idu :%d display failed, ret: %d\n", nIduid_, ret);
        return -1;
    }
    ret = hb_disp_get_disp_done_sync_id(nIduid_, 0);
    if (ret != 0)
    {
        tztek_err("hb_disp_get_disp_done_sync_id idu :%d display failed, ret: %d\n", nIduid_, ret);
        return -1;
    }
    tztek_info("DoDisplay ok\n");
    return 0;
}

// int main(int argc, char *argv[])
// {
//     EnableDisplay("./cfg/idu.json");
//     std::thread *thread_data = new std::thread(InputDataThread);

//     while (1)
//     {
//         usleep(1000 * 1000);
//     }
//     DisableDisplay();
// }
#endif