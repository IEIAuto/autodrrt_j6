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
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <time.h>
#include <fcntl.h>
#include <vector>
#include <atomic>
#include <functional>
#include <mutex>
#include <thread>
#include <ros/ros.h>

#include "hb_ipcf_hal.h"
#include "ipcf_hal_errno.h"


/******************************************************************************/
/*-----------------------------------Macros-----------------------------------*/
/******************************************************************************/
#define SMP_1KB_LEN (2 * 1024)			  /**< sample send and recv data length*/   //###
#define SMP_TIMEOUT_VAL (1000)			  /**< sample recv timeout value*/          //###
#define SMP_USLEEP_1MS (1000u)			  /**< sample sleep 1ms*/
#define SMP_USLEEP_10MS (10000u)		  /**< sample sleep 10ms*/                  //###
#define SMP_SLEEP_1S (1u)				  /**< sample sleep 1s*/
#define SMP_RUN_TIME (1000l)			  /**< sample run time, unit: s*/
#define SMP_100CNT (100u)				  /**< sample 100 counts*/
#define SMP_CHAN_NUM (8)				  /**< sample channel number*/              //###
#define SMP_THREAD_NUM (SMP_CHAN_NUM * 2) /**< sample thread number*/
#define SMP_ROLL_POS (8)				  /**< sample rolling count position*/
#define SMP_CFG_FILE "/app/sample/S83_Sample/S83E02_Communication/ipc_sample/testsuite/ipcfhal_sample_config.json"

struct CanFrame
{
    uint32_t id;
    uint8_t controller;
    uint8_t len;
    uint8_t data[64];
    uint64_t ts_ms;
};

struct th_arg_t
{
	ipcfhal_chan_t ch;	 /**< ipcfhal channel*/
	bool Is_Enable;		 /**< thread status*/
	uint32_t data_len;	 /**< send data length*/
	uint32_t sleep_time; /**< send period*/
};

#define CLOCKFD 3
#define FD_TO_CLOCKID(fd) ((clockid_t)(((~fd) << 3) | CLOCKFD))

typedef struct
{
	uint8_t time_stamp[8]; /* time stamp */
	uint8_t id[4];		   /* CNA id Use Big Endian*/
	uint8_t count;		   /* count from 0-255  */
	uint8_t frameType;	   /* reserved */
	uint8_t channel;	   /* can channel, from can1-can6 */
	uint8_t length;		   /* can frame length in byte */
	uint8_t data[64];	   /* CAN/CANFD data Max 64bytes */
} CAN2IPC_CANFrame_st;

typedef struct
{
	uint8_t startFlag[5]; /* fix value: a5 3c 96 5a a5*/
	uint8_t frameType;	  /* can=0,canfd=1,can/canfd=3 */
	uint8_t count;		  /* rolling counter */
	uint8_t reserved;	  /* reserved,temporary identify how man canmsg packed*/
	uint8_t length[2];	  /* can2IPC msg length in byte Use Big Endian*/
	uint8_t buff[3606];
} CAN2IPC_Msg_st;

#define IPC2CAN_MAX_DATA_LENGTH (4096)
#define CAN2IPC_MSG_MAX_CANFRAMES_BYTES (3000)
uint8_t IPC2CAN_Start_Flag[5] = {0xa5, 0x3c, 0x96, 0x5a, 0xa5};
#define CAN_CONTROLLER_MAX_NUM (10)
#define CAN_FRAME_BUFF_SZIE (64)
/*
	Packing
*/
typedef struct
{
	uint32_t canid;
	uint8_t controllerid;
	uint8_t length;
	uint8_t data[64];
	long long ts;
} pack_canframe_st;

static int32_t count_index[8] = {0};

class IpcCanManager 
{
public:
    using RecvCallback = std::function<void(const CanFrame&)>;

public:
    explicit IpcCanManager();
    ~IpcCanManager();

	bool init();
	bool start();
	// void stop();
	// void deinit();

	// bool sendFrame(uint8_t channel, const CanFrame& frame);
	// void setRecvCallback(RecvCallback cb);

private:
	static void* tx_pthread(void* arg);
	static void* rx_pthread(void* arg);

	pthread_t thread_tid[SMP_THREAD_NUM];
	th_arg_t thread_arg[SMP_CHAN_NUM];

private:
	/*Packing*/
	// void hb_can2ipc_msg_start_proc(CAN2IPC_Msg_st &hb_can2ipc_msg);
	// void hb_can2ipc_msg_end_proc(CAN2IPC_Msg_st &hb_can2ipc_msg);
	// void hb_can2ipc_add_canframe2Msg(CAN2IPC_Msg_st &hb_can2ipc_msg, pack_canframe_st &pack_canframe, uint16_t &index);

	// /*Unpacking*/
	// int hb_Ipc2can_datacheck(uint8_t *data);
	// void hal_can_soc2can_data_analysis(const uint8_t *data, uint16_t length);

private:


private:

    // RecvCallback recv_cb_;
	std::atomic<bool> running_;

    int fd_;
    clockid_t clkid_;

	// const char * json_path_;
};