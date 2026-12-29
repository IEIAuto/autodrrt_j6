#include "interface/ipc_can_manager.hpp"
#include <cstdio>
#include <cstring>
#include <unistd.h>
#include <fcntl.h>
#include <time.h>


IpcCanManager::IpcCanManager(){running_ = false;}

IpcCanManager::~IpcCanManager(){
	ROS_INFO("~IpcCanNode() called, stopping threads...");
}


bool IpcCanManager::init()
{
	ROS_INFO("IPC&CAN init");
	const char* json_path = SMP_CFG_FILE;
	int32_t ret = 0;
	const char *chan_name[SMP_CHAN_NUM] = {
		"cpu2mcu_ins0ch1",
		"cpu2mcu_ins0ch2",
		"cpu2mcu_ins0ch4",
		"cpu2mcu_ins0ch5",
		"cpu2mcu_ins0ch6",
		"cpu2mcu_ins0ch7",
		"cpu2mcu_ins0ch0",
		"cpu2mcu_ins0ch3",
	};
	fd_ = open("/dev/hrtc0", O_RDWR);
	clkid_ = FD_TO_CLOCKID(fd_);

	for (int32_t i = 0; i < SMP_CHAN_NUM; i++)
	{
		/*step1: get channel info by json file*/
		ret = hb_ipcfhal_getchan_byjson(chan_name[i], &thread_arg[i].ch, json_path);
		if (ret < 0)
		{ /* return channel id*/
			printf("%s not found, ret %d\n", chan_name[i], ret);
			return ret;
		}

		/*step2: init channel*/
		ret = hb_ipcfhal_init(&thread_arg[i].ch);
		if (ret < 0)
		{
			printf("%s init failed, ret %d\n", thread_arg[i].ch.name, ret);
			for (int32_t j = 0; j < i; j++)
			{
				hb_ipcfhal_deinit(&thread_arg[j].ch);
			}
			return ret;
		}

		/*step3: config channel*/
		ret = hb_ipcfhal_config(&thread_arg[i].ch);
		if (ret < 0)
		{
			printf("%s config failed, ret %d\n", thread_arg[i].ch.name, ret);
			for (int32_t j = 0; j <= i; j++)
			{
				hb_ipcfhal_deinit(&thread_arg[j].ch);
			}
			return ret;
		}
	}
	ROS_INFO("IPC CAN init success!");
	return true;
}

bool IpcCanManager::start()
{
	ROS_INFO("IPC CAN start...");
	running_ = true;
	for (int32_t i = 0; i < SMP_CHAN_NUM; i++)
	{
		thread_arg[i].sleep_time = SMP_USLEEP_10MS;
		thread_arg[i].data_len = SMP_1KB_LEN;
		thread_arg[i].Is_Enable = true;
		(void)pthread_create(&thread_tid[i*2], NULL, IpcCanManager::tx_pthread, &thread_arg[i]);
		(void)pthread_create(&thread_tid[i*2 + 1], NULL, IpcCanManager::rx_pthread, &thread_arg[i]);

	}
}

void * IpcCanManager::tx_pthread(void *argv)
{

}

void* IpcCanManager::rx_pthread(void* arg)
{

}

/*
void IpcCanManager::shutdown()
{
	for(auto &ctx:channels_){
		ctx.running = false;
		usleep(10000);

		if(ctx.tx_thread.joinable()) ctx.tx_thread.detach();
		if(ctx.rx_thread.joinable()) ctx.rx_thread.detach();

		hb_ipcfhal_deinit(&ctx.ch);
	}
}*/
/*
void IpcCanManager::setRecvCallback(RecvCallback cb)
{
	recv_cb_ = cb;
}
*/


