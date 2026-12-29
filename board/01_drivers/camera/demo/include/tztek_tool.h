#pragma once
#include <stdio.h>
#include <unistd.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <sys/types.h>
#include <stdarg.h>
#include <iostream>
#include <fstream>
#include <string.h>
#include <fcntl.h>
#include <signal.h>
#include <errno.h>
#include "tztek_log.h"
#include "cam_diag_inject.h"
#define CAM_MAX_CAM 24

// 识别整数的 BIT 位
int getBitValue(int num, int bitPosition) {
    // 使用位运算操作符进行位识别
    int bitValue = (num >> bitPosition) & 1;
    return bitValue;
}
/**
 * 判断文件是否包含指定字符串
 * 
 * @param filePath 要读取的文件路径
 * @param searchString 要搜索的字符串
 * @return 如果文件包含指定字符串，则返回true；否则返回false
 */
bool containsString(const std::string& filePath, const std::string& searchString) {
    std::ifstream file(filePath);
    if (!file) {
        std::cerr << "Failed to open file: " << filePath << std::endl;
        return false;
    }

    std::string line;
    while (std::getline(file, line)) {
        if (line.find(searchString) != std::string::npos) {
            file.close();
            return true;
        }
    }

    file.close();
    return false;
}

int sensor_system(const char *pCmd)
{
    pid_t pid;
    struct sigaction sa, intr, quit;
    int status = 0;

    if (pCmd == NULL)
    {
        return 1;
    }

    sa.sa_handler = SIG_IGN;
    sa.sa_flags = 0;
    sigemptyset(&sa.sa_mask);
    if ((sigaction(SIGINT, &sa, &intr) < 0) || (sigaction(SIGQUIT, &sa, &quit) < 0))
    {
        return -1;
    }

    pid = vfork();
    if (pid == 0)
    {
        char achCmd[2048] = {0};
        strncpy(achCmd, pCmd, sizeof(achCmd) - 1);
        char *achArgv[4] = {(char *)"/bin/sh", (char *)"-c", achCmd, NULL};
        for (int nfd = 3; nfd < 4096; nfd++)
        {
            if (close(nfd) != 0)
            {
                break;
            }
        }
        (void)sigaction(SIGINT, &intr, (struct sigaction *)NULL);
        (void)sigaction(SIGQUIT, &quit, (struct sigaction *)NULL);

        int childRet = execv("/bin/sh", achArgv);
        if (childRet < 0)
        {
            printf("%s failed %d errno =%d  %s!\n", pCmd, childRet, errno, strerror(errno));
            _exit(childRet);
        }
    }
    else if (pid < 0)
    {
        return -1;
    }
    else
    {
        int n;

        do
        {
            n = waitpid(pid, &status, 0);
        } while (n == -1 && errno == EINTR);

        if (n != pid)
        {
            status = -1;
        }
    }

    if (sigaction(SIGINT, &intr, (struct sigaction *)NULL) ||
        sigaction(SIGQUIT, &quit, (struct sigaction *)NULL) != 0)
    {
        return -1;
    }
    return status;
}

static int reset_power(int power_type)
{
    printf("Normal power on/off mode\n");

    sensor_system("echo 0 > /sys/class/tz_gpio/gpio_poc1_en/value"); // host0/1
    sensor_system("i2ctransfer  -f -y 4 w3@0x29 0x00 0x10 0x10");    // host2
    sensor_system("echo 0 > /sys/class/tz_gpio/gpio_poc3_en/value"); // host3

    printf("camera power off\n");

    sensor_system("i2ctransfer  -f -y 0 w3@0x4a 0x00 0x10 0x80");
    sensor_system("i2ctransfer  -f -y 1 w3@0x4a 0x00 0x10 0x80");
    sensor_system("i2ctransfer  -f -y 2 w3@0x2d 0x00 0x13 0x40");
    sensor_system("i2ctransfer  -f -y 3 w3@0x2d 0x00 0x13 0x40");

    printf("reset deserializer'registers ok\n");

    usleep(1000 * 1000);

    sensor_system("echo 1 > /sys/class/tz_gpio/gpio_poc1_en/value"); // host0/1
    sensor_system("i2ctransfer  -f -y 4 w3@0x29 0x00 0x10 0x1f");    // host2
    sensor_system("echo 1 > /sys/class/tz_gpio/gpio_poc3_en/value"); // host3
    printf("camera power on\n");
    usleep(100 * 1000);
    printf("j5 cam reset ok\n");
    return 0;
}

bool intToBool(int i)
{
    if (i == 0)
    {
        return false;
    }
    else
    {
        return true;
    }
}

std::string charToString(const uint8_t* charString) {
    std::string SNdata;

      // 将每个元素转换为字符并拼接到结果字符串中
    for (int i = 0; i < 40; i++) {
        printf("%c ",charString[i]);
        SNdata += static_cast<char>(charString[i]);
    }
    
    return SNdata;
}

int get_sensor_parameter(int port_mask)
{
	int ret = 0;
    cam_parameter_t cam_param;

    for (int pipeid = 0; pipeid < CAM_MAX_CAM; pipeid++)
    {
        if(1 & port_mask >> pipeid) {
            printf("\n******pipeid:%d, camera's intrinsic_parameter is:******\n", pipeid);
            ret = hb_cam_get_sns_info(pipeid, &cam_param, 3);
            if(ret != 0)
            {
                printf("get sensor parameter failed\n");
                return ret;
            }

            printf("weight: %d\n", cam_param.sns_param.width);
            printf("height: %d\n", cam_param.sns_param.height);
            printf("fps: %f\n", cam_param.sns_param.fps);
            sensor_intrinsic_parameter_t *sip;
            sip = (sensor_intrinsic_parameter_t *)malloc(sizeof(sensor_intrinsic_parameter_t));
            memcpy(sip, &cam_param.sns_intrinsic_param, sizeof(sensor_intrinsic_parameter_t));

            printf("img_h: %d\n", sip->image_height);
            printf("img_w: %d\n", sip->image_width);
            printf("cam_type: 0x%x\n", sip->cam_type);
            printf("major_version: 0x%x\n", sip->major_version);
            printf("minor_version: 0x%x\n", sip->minor_version);
            printf("vendor_id: 0x%x\n", sip->vendor_id);
            printf("module_serial: 0x%x\n", sip->module_serial);

            printf("focal_u: %0.12f\n", sip->focal_u);
            printf("focal_v: %0.12f\n", sip->focal_v);
            printf("center_u: %0.12f\n", sip->center_u);
            printf("center_v: %0.12f\n", sip->center_v);

            printf("fov: %0.1f\n", sip->hfov);
            printf("k1: %0.12f\n", sip->k1);
            printf("k2: %0.12f\n", sip->k2);
            printf("p1: %0.12f\n", sip->p1);
            printf("p2: %0.12f\n", sip->p2);

            printf("k3: %0.12f\n", sip->k3);
            printf("k4: %0.12f\n", sip->k4);
            printf("k5: %0.12f\n", sip->k5);
            printf("k6: %0.12f\n", sip->k6);

            printf("module_id: %d\n", sip->module_id);
            printf("year: %d\n", sip->year);
            printf("month: %d\n", sip->month);
            printf("day: %d\n", sip->day);
            printf("module_falg: %d\n", sip->module_falg);

            printf("efl_flag: %d\n", sip->efl_flag);
            printf("cod_flag: %d\n", sip->cod_flag);
            printf("pp_flag: %d\n", sip->pp_flag);
            printf("distort_params: %d\n", sip->distort_params);
            printf("distort_model_type: %d\n", sip->distort_model_type);

            printf("pp_x: %0.12f\n", sip->pp_x);
            printf("pp_y: %0.12f\n", sip->pp_y);
            printf("cam_skew: %0.12f\n", sip->cam_skew);
            printf("k7: %0.12f\n", sip->k7);
            printf("k8: %0.12f\n", sip->k8);

            printf("k9: %0.12f\n", sip->k9);
            printf("k10: %0.12f\n", sip->k10);
            printf("k11: %0.12f\n", sip->k11);
            printf("k12: %0.12f\n", sip->k12);
            printf("k13: %0.12f\n", sip->k13);
            printf("k14: %0.12f\n", sip->k14);

            printf("focal_u_2: %0.12f\n", sip->focal_u_2);
            printf("focal_v_2: %0.12f\n", sip->focal_v_2);
            printf("center_u_2: %0.12f\n", sip->center_u_2);
            printf("center_v_2: %0.12f\n", sip->center_v_2);

            printf("k1_2: %0.12f\n", sip->k1_2);
            printf("k2_2: %0.12f\n", sip->k2_2);
            printf("k3_2: %0.12f\n", sip->k3_2);
            printf("k4_2: %0.12f\n", sip->k4_2);
            printf("SN_code: ");
            for (int i = 0; i < 32; i++) {
                    if (sip->serial_num[i] > 127) {
                        printf("\nget serial_num error\n");
                        break;
                    }
                    printf("%c", sip->serial_num[i]);
            }
            printf("\n");
            free(sip);
        }
    }
        
	return RET_OK;
}

static std::vector<int> get_hb_j5_json(std::vector<int>& channum)
{  
    int chan = 0;
    // 从文件中读取JSON数据
    FILE* file = fopen("./cfg/hb_j5dev.json", "r");
    if (file == NULL) {
        printf("Failed to open JSON file.\n");
        return channum;
    }

    // 获取文件长度
    fseek(file, 0, SEEK_END);
    long file_size = ftell(file);
    rewind(file);

    // 分配内存存储JSON数据
    char* json_data = (char*)malloc(file_size + 1);
    if (json_data == NULL) {
        printf("Failed to allocate memory for JSON data.\n");
        fclose(file);
        return channum;
    }

    // 读取JSON数据到内存
    if (fread(json_data, 1, file_size, file) != file_size) {
        printf("Failed to read JSON data from file.\n");
        free(json_data);
        fclose(file);
        return channum;
    }
    // printf("file_size:%d\n", file_size);
    // printf("json_data:%s\n", json_data);


    // 关闭文件
    fclose(file);

    // 解析 JSON 数据
    cJSON* root = cJSON_Parse(json_data);
    if (root == NULL) {
        printf("Failed to parse JSON data.\n");
        return channum;
    }

    // 获取 port_number 和 port_mask
    cJSON* config = cJSON_GetObjectItem(root, "config_0");
    if (config == NULL) {
        printf("Failed to get 'config_0' object.\n");
        cJSON_Delete(root);
        return channum;
    }

    cJSON* portNumber = cJSON_GetObjectItem(config, "port_number");
    cJSON* portMask = cJSON_GetObjectItem(config, "port_mask");
    if (portNumber == NULL && portMask == NULL) 
    {
        printf("Failed to get 'port_number' or 'port_mask'.\n");
        cJSON_Delete(root);
        return channum;
    }
    else if (portMask == NULL)
    {
        chan = portNumber->valueint;
        for (int i = 0; i < chan; i++)
        {
            channum.push_back(i);
        }
    }
    else
    {
        chan = portMask->valueint;
        int bit_position = 0;
        while (chan > 0) {
        if (chan & 1) {
            channum.push_back(bit_position);
        }
        chan >>= 1;
        bit_position++;
    }

    }

    // 释放内存
    cJSON_Delete(root);
    return channum;
}

cJSON *cJSON_GetObjectItemCaseSensitive(const cJSON *const object, const char *const name) {
    if ((object == NULL) || (name == NULL)) {
        return NULL;
    }

    for (cJSON *child = object->child; child != NULL; child = child->next) {
        if ((child->string != NULL) && (strcmp(child->string, name) == 0)) {
            return child;
        }
    }

    return NULL;
}

#if(0)
static int32_t get_vpm_gdc_param(int32_t port, gdc_data_t &gdc)
{  
    int ret = 0;
    char pipe_id[12];
    char gdc_node[12];
    // 从文件中读取JSON数据
    FILE* file = fopen("./cfg/vpm_config.json", "r");
    if (file == NULL) {
        printf("Failed to open JSON file.\n");
        return -1;
    }

    // 获取文件长度
    fseek(file, 0, SEEK_END);
    long file_size = ftell(file);
    rewind(file);

    // 分配内存存储JSON数据
    char* json_data = (char*)malloc(file_size + 1);
    if (json_data == NULL) {
        printf("Failed to allocate memory for JSON data.\n");
        fclose(file);
        return -1;
    }

    // 读取JSON数据到内存
    if (fread(json_data, 1, file_size, file) != file_size) {
        printf("Failed to read JSON data from file.\n");
        free(json_data);
        fclose(file);
        return -1;
    }

    // 关闭文件
    fclose(file);

    // 解析 JSON 数据
    cJSON* root = cJSON_Parse(json_data);
    if (root == NULL) {
        printf("Failed to parse JSON data.\n");
        return -1;
    }
    
    // 将pipeline + pipeid组成字段
    sprintf(pipe_id, "pipeline%d", port);
    // 获取对应pipeline下的信息
    cJSON* config = cJSON_GetObjectItem(root, pipe_id);
    if (config == NULL) {
        printf("Failed to get 'pipeline' object.\n");
        cJSON_Delete(root);
        return -1;
    }
    
    sprintf(gdc_node, "gdc_node%d", 0);
    cJSON* gdcNode = cJSON_GetObjectItem(config, gdc_node);
    if (gdcNode == NULL) {
        printf("Failed to get 'gdc_node' object.\n");
        cJSON_Delete(root);
        return -1;
    }

    cJSON *input_width = cJSON_GetObjectItemCaseSensitive(gdcNode, "input_width");
    cJSON *input_height = cJSON_GetObjectItemCaseSensitive(gdcNode, "input_height");
    cJSON *output_width = cJSON_GetObjectItemCaseSensitive(gdcNode, "output_width");
    cJSON *output_height = cJSON_GetObjectItemCaseSensitive(gdcNode, "output_height");

    // gdc.input_width = input_width->valueint;
    // gdc.input_height = input_height->valueint;
    // gdc.input_stride = input_width->valueint;
    // gdc.output_width = output_width->valueint;
    // gdc.output_height = output_height->valueint;
    // gdc.output_stride = output_width->valueint;

    cJSON_Delete(config);
    return 0;
}
#endif