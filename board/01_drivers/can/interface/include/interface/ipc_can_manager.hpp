#pragma once

#include <sys/time.h>
#include <unistd.h>
#include <stdio.h>
#include <string.h>
#include <getopt.h>
#include <pthread.h>
#include <semaphore.h>
#include <signal.h>
#include <stdint.h>
#include <stdlib.h>
#include <time.h>
#include <fcntl.h>
#include <chrono>

#include <array>
#include <atomic>
#include <condition_variable>
#include <mutex>
#include <queue>
#include <thread>
#include <vector>

#include "hb_ipcf_hal.h"
#include "ipcf_hal_errno.h"

#include <rclcpp/rclcpp.hpp>
#include "interface/can_frame.hpp"

/******************************************************************************/
/*-----------------------------------Macros-----------------------------------*/
/******************************************************************************/
#define SMP_1KB_LEN (2 * 1024)
#define SMP_TIMEOUT_VAL (1000)
#define SMP_USLEEP_1MS (1000u)
#define SMP_USLEEP_10MS (10000u)
#define SMP_SLEEP_1S (1u)
#define SMP_RUN_TIME (1000l)
#define SMP_100CNT (100u)
#define SMP_CHAN_NUM (8)
#define SMP_THREAD_NUM (SMP_CHAN_NUM * 2)
#define SMP_ROLL_POS (8)
#define SMP_CFG_FILE "/app/sample/S83_Sample/S83E02_Communication/ipc_sample/testsuite/ipcfhal_sample_config.json"

#define __APP_NAME__ "Ipc&Can"

struct th_arg_t
{
    ipcfhal_chan_t ch;
    bool Is_Enable;
    uint32_t data_len;
    uint32_t sleep_time;
    uint8_t controller_id;   // 新增：明确当前线程对应哪个CAN controller
};

#define CLOCKFD 3
#define FD_TO_CLOCKID(fd) ((clockid_t)(((~fd) << 3) | CLOCKFD))

typedef struct
{
    uint8_t time_stamp[8];
    uint8_t id[4];
    uint8_t count;
    uint8_t frameType;
    uint8_t channel;
    uint8_t length;
    uint8_t data[64];
} CAN2IPC_CANFrame_st;

typedef struct
{
    uint8_t startFlag[5];
    uint8_t frameType;
    uint8_t count;
    uint8_t reserved;
    uint8_t length[2];
    uint8_t buff[3606];
} CAN2IPC_Msg_st;

#define IPC2CAN_MAX_DATA_LENGTH (4096)
#define CAN2IPC_MSG_MAX_CANFRAMES_BYTES (3000)
static constexpr uint8_t IPC2CAN_Start_Flag[5] = {0xa5, 0x3c, 0x96, 0x5a, 0xa5};

#define CAN_CONTROLLER_MAX_NUM (10)
#define CAN_FRAME_BUFF_SZIE (64)

typedef struct
{
    uint32_t canid;
    uint8_t controllerid;
    uint8_t length;
    uint8_t data[64];
    long long ts;
} pack_canframe_st;

class IpcCanManager
{
public:
    IpcCanManager();
    ~IpcCanManager();

    bool init();
    bool start();
    void stop();
    void deinit();

    bool pushTxFrame(const RosCanFrame& frame);
    bool popRxFrame(RosCanFrame& frame);

private:
    void pushRxFrame(const RosCanFrame& frame);

    void txThread(th_arg_t* arg);
    void rxThread(th_arg_t* arg);

    uint8_t threadIndexToControllerId(int32_t idx) const;
    int32_t controllerIdToThreadIndex(uint8_t controller_id) const;

    void hb_can2ipc_msg_start_proc(CAN2IPC_Msg_st &hb_can2ipc_msg);
    void hb_can2ipc_msg_end_proc(CAN2IPC_Msg_st &hb_can2ipc_msg);
    void hb_can2ipc_add_canframe2Msg(CAN2IPC_Msg_st &hb_can2ipc_msg,
                                     pack_canframe_st &pack_canframe,
                                     uint16_t &index);

    int hb_Ipc2can_datacheck(uint8_t *data);
    void hal_can_soc2can_data_analysis(const uint8_t *data, uint16_t length);

private:
    th_arg_t thread_arg_[SMP_CHAN_NUM];
    std::vector<std::thread> threads_;

    std::array<std::queue<RosCanFrame>, CAN_CONTROLLER_MAX_NUM> tx_queues_;
    std::array<std::mutex, CAN_CONTROLLER_MAX_NUM> tx_mutexes_;

    std::queue<RosCanFrame> rx_queue_;
    std::mutex rx_mutex_;
    std::condition_variable rx_cv_;

    std::atomic<bool> running_;
    int fd_;
    clockid_t clkid_;
};
