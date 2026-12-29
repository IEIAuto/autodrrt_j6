#include <bits/stdc++.h>
#include "mgr_camera.h"
#include "tztek_log.h"
#include "hb_vio_interface.h"
#include "tztek_tool.h"

cv::Mat createResizeRemapTable(const cv::Size& srcSize) {
    float scale = 2.0f;
    // 输出尺寸根据缩放因子计算
    cv::Size dstSize(static_cast<int>(srcSize.width / scale), static_cast<int>(srcSize.height / scale));
    cv::Mat remap_table(dstSize, CV_32FC2); // 2通道浮点矩阵，存储(x, y)坐标

    for (int y = 0; y < dstSize.height; ++y) {
        for (int x = 0; x < dstSize.width; ++x) {
            // 计算原图中的坐标
            float srcX = x * scale;
            float srcY = y * scale;

            // 存储映射关系
            remap_table.at<cv::Vec2f>(y, x) = cv::Vec2f(srcX, srcY);
        }
    }

    return remap_table;
}

cv::Mat createSymmetryRemapTable(const cv::Size& srcSize) {
    // 输出尺寸为原图的一半
    cv::Size dstSize(srcSize.width / 2, srcSize.height / 2);
    cv::Mat remap_table(dstSize, CV_32FC2); // 2通道浮点矩阵，存储(x, y)坐标
    
    // 原图中心点
    float srcCenterX = (srcSize.width - 1) / 2.0f;
    float srcCenterY = (srcSize.height - 1) / 2.0f;
    
    // 缩放因子（目标图像到原图像的比例）
    float scale = 2.0f;
    
    for (int y = 0; y < dstSize.height; ++y) {
        for (int x = 0; x < dstSize.width; ++x) {
            // 计算目标图像中的点相对于中心点的坐标
            float relX = x - dstSize.width / 2.0f;
            float relY = y - dstSize.height / 2.0f;
            
            // 应用对称变换（反转方向）和缩放
            float srcX = srcCenterX - relX * scale;
            float srcY = srcCenterY - relY * scale;
            
            // 存储映射关系
            remap_table.at<cv::Vec2f>(y, x) = cv::Vec2f(srcX, srcY);
        }
    }
    
    return remap_table;
}

cv::Mat createRotation90RemapTable(const cv::Size& srcSize) {
    // 输出尺寸为原图的宽高互换
    cv::Size dstSize(srcSize.height, srcSize.width);
    cv::Mat remap_table(dstSize, CV_32FC2); // 2通道浮点矩阵，存储(x, y)坐标

    for (int y = 0; y < dstSize.height; ++y) {
        for (int x = 0; x < dstSize.width; ++x) {
            // 计算旋转90度后的原图坐标
            float srcX = y; // 目标图像的 y 对应原图的 x
            float srcY = srcSize.height - 1 - x; // 目标图像的 x 对应原图的倒置 y

            // 存储映射关系
            remap_table.at<cv::Vec2f>(y, x) = cv::Vec2f(srcX, srcY);
        }
    }

    return remap_table;
}


int main(int argc, char *argv[]) {
    int ret = 0;
    int cam_num = 0;
    int port_mask = 0;
    tztek_crit("main success");
    
    // VIO初始化：
    ret = hb_vio_init("./cfg/vpm_config.json");
    if (ret < 0) {
        tztek_err("hb_vio_init fail, ret: %d", ret);
        return ret;
    }

    // 相机初始化
    ret = hb_cam_init(0, "./cfg/hb_j6dev.json");
    if (ret < 0) {
        tztek_err("hb_cam_init fail, ret: %d", ret);
        return ret;
    }
    tztek_crit("hb_cam_init success");

    // 相机掩码
    if (argc >= 2)
    {
        port_mask = atoi(argv[1]);
    }

#ifdef SUPPORT_GDC
    port_mask = TZTEK_CAM_Init("./cfg/hb_j6dev.json");
    if (port_mask < 0) {
        tztek_err("TZTEK_CAM_Init failed");
        return -1;
    }
#endif    

#ifdef SUPPORT_GETPARM
    tztek_info("get sensor parameter");
    get_sensor_parameter(port_mask);
    return 0;
#endif

#ifdef SUPPORT_GDC
    cv::Mat remap_table;
    // remap_table = createSymmetryRemapTable(cv::Size(1920, 1536));
    remap_table = createResizeRemapTable(cv::Size(1920, 1536));
    // remap_table = createRotation90RemapTable(cv::Size(1920, 1536));
#endif
    tztek_crit("port_mask: %d", port_mask);
    CCameraMgr *cams[cam_num];
    for (int i = 0; i < CAM_MAX_CAM; i++)
    {
        if (1 & port_mask >> i )
        {
            cams[i] = new CCameraMgr(i);
            tztek_crit(" port_mask:%d,port : %d is used", port_mask,i);

#ifdef SUPPORT_GDC
            cams[i]->setRemapTable(remap_table);
#endif
            cams[i]->start();  
        }
    }

    // 循环
    while (true) {
        usleep(1000 * 1000);
    }

    ret = hb_cam_deinit(0);
    if (ret < 0) {
        tztek_err("hb_cam_deinit fail, ret: %d", ret);
        return ret;
    }
    ret = hb_vio_deinit();
    if (ret < 0) {
        tztek_err("hb_vio_deinit fail, ret: %d", ret);
        return ret;
    }

    return RET_OK;
}