#include "interface/ipc_can_manager.hpp"

#include <cstdio>
#include <cstring>
#include <unistd.h>
#include <fcntl.h>
#include <time.h>

IpcCanManager::IpcCanManager()
{
    running_ = false;
    fd_ = -1;
    clkid_ = 0;
}

IpcCanManager::~IpcCanManager()
{
    printf("[%s] ~IpcCanManager() called, stopping threads...\n", __APP_NAME__);
    if (running_) {
        stop();
    }
    deinit();
}

uint8_t IpcCanManager::threadIndexToControllerId(int32_t idx) const
{
    static const uint8_t controller_map[SMP_CHAN_NUM] = {1, 2, 4, 5, 6, 7, 8, 9};
    if (idx < 0 || idx >= SMP_CHAN_NUM) {
        return 0;
    }
    return controller_map[idx];
}

int32_t IpcCanManager::controllerIdToThreadIndex(uint8_t controller_id) const
{
    switch (controller_id) {
        case 1: return 0;
        case 2: return 1;
        case 4: return 2;
        case 5: return 3;
        case 6: return 4;
        case 7: return 5;
        case 8: return 6;
        case 9: return 7;
        default: return -1;
    }
}

bool IpcCanManager::init()
{
    printf("[%s] IPC&CAN init...\n", __APP_NAME__);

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
    if (fd_ < 0) {
        printf("[%s] open /dev/hrtc0 failed\n", __APP_NAME__);
        return false;
    }
    clkid_ = FD_TO_CLOCKID(fd_);

    for (int32_t i = 0; i < SMP_CHAN_NUM; i++)
    {
        thread_arg_[i].controller_id = threadIndexToControllerId(i);

        ret = hb_ipcfhal_getchan_byjson(chan_name[i], &thread_arg_[i].ch, json_path);
        if (ret < 0)
        {
            printf("%s not found, ret %d\n", chan_name[i], ret);
            return false;
        }

        ret = hb_ipcfhal_init(&thread_arg_[i].ch);
        if (ret < 0)
        {
            printf("%s init failed, ret %d\n", thread_arg_[i].ch.name, ret);
            for (int32_t j = 0; j < i; j++)
            {
                hb_ipcfhal_deinit(&thread_arg_[j].ch);
            }
            return false;
        }

        ret = hb_ipcfhal_config(&thread_arg_[i].ch);
        if (ret < 0)
        {
            printf("%s config failed, ret %d\n", thread_arg_[i].ch.name, ret);
            for (int32_t j = 0; j <= i; j++)
            {
                hb_ipcfhal_deinit(&thread_arg_[j].ch);
            }
            return false;
        }
    }

    printf("[%s] IPC CAN init success!\n", __APP_NAME__);
    return true;
}

bool IpcCanManager::start()
{
    printf("[%s] IPC CAN start...\n", __APP_NAME__);

    running_ = true;
    threads_.clear();
    threads_.reserve(SMP_THREAD_NUM);

    for (int32_t i = 0; i < SMP_CHAN_NUM; i++) {
        thread_arg_[i].sleep_time = SMP_USLEEP_10MS;
        thread_arg_[i].data_len = SMP_1KB_LEN;
        thread_arg_[i].Is_Enable = true;

        threads_.emplace_back(&IpcCanManager::txThread, this, &thread_arg_[i]);
        threads_.emplace_back(&IpcCanManager::rxThread, this, &thread_arg_[i]);
    }

    printf("[%s] All TX/RX threads started...\n", __APP_NAME__);
    return true;
}

void IpcCanManager::stop()
{
    running_ = false;

    for (int32_t i = 0; i < SMP_CHAN_NUM; i++) {
        thread_arg_[i].Is_Enable = false;
    }

    for (auto& t : threads_) {
        if (t.joinable()) {
            t.join();
        }
    }
}

void IpcCanManager::deinit()
{
    printf("[%s] IPC CAN deinit\n", __APP_NAME__);

    for (int32_t i = 0; i < SMP_CHAN_NUM; i++) {
        hb_ipcfhal_deinit(&thread_arg_[i].ch);
    }

    if (fd_ >= 0) {
        close(fd_);
        fd_ = -1;
    }
}

bool IpcCanManager::pushTxFrame(const RosCanFrame& frame)
{
    if (frame.channel >= CAN_CONTROLLER_MAX_NUM) {
        printf("[%s] invalid tx channel: %u\n", __APP_NAME__, frame.channel);
        return false;
    }

    const int32_t thread_idx = controllerIdToThreadIndex(frame.channel);
    if (thread_idx < 0) {
        printf("[%s] unsupported controller id: %u\n", __APP_NAME__, frame.channel);
        return false;
    }

    std::lock_guard<std::mutex> lock(tx_mutexes_[frame.channel]);
    tx_queues_[frame.channel].push(frame);
    return true;
}

void IpcCanManager::pushRxFrame(const RosCanFrame& frame)
{
    std::lock_guard<std::mutex> lock(rx_mutex_);
    rx_queue_.push(frame);
    rx_cv_.notify_one();
}

bool IpcCanManager::popRxFrame(RosCanFrame& frame)
{
    std::lock_guard<std::mutex> lock(rx_mutex_);
    if (rx_queue_.empty()) {
        return false;
    }
    frame = rx_queue_.front();
    rx_queue_.pop();
    return true;
}

void IpcCanManager::txThread(th_arg_t* pth_arg)
{
    if (!pth_arg) {
        return;
    }

    int32_t ret = 0;
    uint32_t tx_cnt = 0, fail_cnt = 0u;
    uint16_t hb_can2ipc_msg_bufferidx = 0;
    CAN2IPC_Msg_st hb_can2ipc_msg;
    pack_canframe_st pack_canframe;

    memset(&hb_can2ipc_msg, 0, sizeof(CAN2IPC_Msg_st));
    memset(&pack_canframe, 0, sizeof(pack_canframe_st));

    const uint8_t controller_id = pth_arg->controller_id;

    // uint64_t tx_send_count_stat = 0;   //DEBUG
    // auto tx_stat_start = std::chrono::steady_clock::now(); //DEBUG

    while (running_ && pth_arg->Is_Enable)
    {
        RosCanFrame ros_frame{};
        bool has_data = false;
        {
            std::lock_guard<std::mutex> lock(tx_mutexes_[controller_id]);
            if (!tx_queues_[controller_id].empty()) {
                ros_frame = tx_queues_[controller_id].front();
                tx_queues_[controller_id].pop();
                has_data = true;
            }
        }

        if (!has_data) {
            usleep(pth_arg->sleep_time);
            continue;
        }

        ++tx_cnt;
        hb_can2ipc_msg_bufferidx = 0;
        memset(&hb_can2ipc_msg, 0, sizeof(CAN2IPC_Msg_st));
        memset(&pack_canframe, 0, sizeof(pack_canframe_st));

        hb_can2ipc_msg_start_proc(hb_can2ipc_msg);

        pack_canframe.canid = ros_frame.can_id;
        pack_canframe.controllerid = ros_frame.channel;
        pack_canframe.length = ros_frame.dlc;
        memcpy(pack_canframe.data, ros_frame.data, ros_frame.dlc);

        hb_can2ipc_add_canframe2Msg(hb_can2ipc_msg, pack_canframe, hb_can2ipc_msg_bufferidx);
        hb_can2ipc_msg_end_proc(hb_can2ipc_msg);

        ret = hb_ipcfhal_send((uint8_t *)&hb_can2ipc_msg, sizeof(CAN2IPC_Msg_st), &pth_arg->ch);
        if (ret != (int32_t)sizeof(CAN2IPC_Msg_st))
        {
            printf("Ins[%u]Ch[%u]Ctrl[%u]TxCnt[%u] send failed\n",
                   pth_arg->ch.instance, pth_arg->ch.id, controller_id, tx_cnt);
            fail_cnt++;
        }
        // if (ret == (int32_t)sizeof(CAN2IPC_Msg_st)) {
        // tx_send_count_stat++;

        // auto now = std::chrono::steady_clock::now();
        // double elapsed = std::chrono::duration<double>(now - tx_stat_start).count();

        // if (elapsed >= 1.0) {
        //     double hz = static_cast<double>(tx_send_count_stat) / elapsed;

        //     if (controller_id == 5) {
        //         printf("[IPC TX RATE] controller=%u actual_send_rate=%.2f Hz send_count=%lu\n",
        //             controller_id,
        //             hz,
        //             tx_send_count_stat);
        //         fflush(stdout);
        //     }

        //     tx_send_count_stat = 0;
        //     tx_stat_start = now;
        //     }
        // }
        usleep(pth_arg->sleep_time);
    }
}

void IpcCanManager::rxThread(th_arg_t* pth_arg)
{
    if (!pth_arg) {
        return;
    }

    int32_t ret = 0;
    uint8_t data[SMP_1KB_LEN] = {0u};
    int32_t timeout = SMP_TIMEOUT_VAL;
    uint16_t recv_length = 0;
    CAN2IPC_Msg_st *ipc2can_msg_ptr;

    while (pth_arg->Is_Enable && running_)
    {
        memset(data, 0u, pth_arg->data_len);
        ret = hb_ipcfhal_recv(data, SMP_1KB_LEN, timeout, &pth_arg->ch);
        if (ret != -IPCF_HAL_E_TIMEOUT && ret < 0)
        {
            printf("Ins[%u]Ch[%u] recv failed: %d\n",
                   pth_arg->ch.instance, pth_arg->ch.id, ret);
            pth_arg->Is_Enable = false;
            break;
        }

        if (memcmp(data, IPC2CAN_Start_Flag, 5) == 0)
        {
            ipc2can_msg_ptr = (CAN2IPC_Msg_st *)&data[0];
            if (hb_Ipc2can_datacheck(data) == 0)
            {
                recv_length = (ipc2can_msg_ptr->length[0] << 8) + ipc2can_msg_ptr->length[1];
                hal_can_soc2can_data_analysis(&ipc2can_msg_ptr->buff[0], recv_length);
            }
        }
    }
}

void IpcCanManager::hb_can2ipc_msg_start_proc(CAN2IPC_Msg_st &hb_can2ipc_msg)
{
    hb_can2ipc_msg.startFlag[0] = 0xA5;
    hb_can2ipc_msg.startFlag[1] = 0x3C;
    hb_can2ipc_msg.startFlag[2] = 0x96;
    hb_can2ipc_msg.startFlag[3] = 0x5A;
    hb_can2ipc_msg.startFlag[4] = 0xA5;
    hb_can2ipc_msg.frameType = 0x2;
    hb_can2ipc_msg.reserved = 0;
}

void IpcCanManager::hb_can2ipc_msg_end_proc(CAN2IPC_Msg_st &hb_can2ipc_msg)
{
    uint16_t crc = 0;
    uint16_t j = 0;
    uint8_t *ptr_msg;
    uint16_t crc_len;
    uint16_t can2ipc_msg_len;

    can2ipc_msg_len = (uint16_t)(hb_can2ipc_msg.length[0] << 8) + hb_can2ipc_msg.length[1];
    crc_len = can2ipc_msg_len + (&hb_can2ipc_msg.buff[0] - &hb_can2ipc_msg.startFlag[0]);
    ptr_msg = &hb_can2ipc_msg.startFlag[0];

    for (j = 0; j < crc_len; j++) {
        crc += ptr_msg[j];
    }

    hb_can2ipc_msg.buff[can2ipc_msg_len] = (uint8_t)(crc >> 8);
    hb_can2ipc_msg.buff[can2ipc_msg_len + 1] = (uint8_t)(crc & 0xff);
    hb_can2ipc_msg.buff[can2ipc_msg_len + 2] = '\n';
    hb_can2ipc_msg.buff[can2ipc_msg_len + 3] = '\n';
    hb_can2ipc_msg.buff[can2ipc_msg_len + 4] = '\t';
    hb_can2ipc_msg.buff[can2ipc_msg_len + 5] = '\t';
}

void IpcCanManager::hb_can2ipc_add_canframe2Msg(CAN2IPC_Msg_st &hb_can2ipc_msg,
                                                 pack_canframe_st &pack_canframe,
                                                 uint16_t &index)
{
    uint8_t can_frame_size = 0;
    uint16_t frame_length = 0;
    uint32_t id = 0;
    CAN2IPC_CANFrame_st *ptr_can2ipc_canframe;

    frame_length = pack_canframe.length;
    can_frame_size = sizeof(CAN2IPC_CANFrame_st) - 64 + frame_length;

    if (CAN2IPC_MSG_MAX_CANFRAMES_BYTES >= (can_frame_size + index))
    {
        ptr_can2ipc_canframe = (CAN2IPC_CANFrame_st *)&hb_can2ipc_msg.buff[index];

        ptr_can2ipc_canframe->time_stamp[0u] = (pack_canframe.ts >> 56u);
        ptr_can2ipc_canframe->time_stamp[1u] = (pack_canframe.ts >> 48u);
        ptr_can2ipc_canframe->time_stamp[2u] = (pack_canframe.ts >> 40u);
        ptr_can2ipc_canframe->time_stamp[3u] = (pack_canframe.ts >> 32u);
        ptr_can2ipc_canframe->time_stamp[4u] = (pack_canframe.ts >> 24u);
        ptr_can2ipc_canframe->time_stamp[5u] = (pack_canframe.ts >> 16u);
        ptr_can2ipc_canframe->time_stamp[6u] = (pack_canframe.ts >> 8u);
        ptr_can2ipc_canframe->time_stamp[7u] = (pack_canframe.ts >> 0u);

        id = pack_canframe.canid;
        ptr_can2ipc_canframe->id[0] = (id >> 24u);
        ptr_can2ipc_canframe->id[1] = (id >> 16u);
        ptr_can2ipc_canframe->id[2] = (id >> 8u);
        ptr_can2ipc_canframe->id[3] = (id >> 0u);

        ptr_can2ipc_canframe->channel = pack_canframe.controllerid;
        ptr_can2ipc_canframe->frameType = 0x00;
        ptr_can2ipc_canframe->length = frame_length;
        memcpy(&(ptr_can2ipc_canframe->data[0u]), pack_canframe.data, frame_length);

        index += can_frame_size;
        hb_can2ipc_msg.length[0] = (uint8_t)(index >> 8);
        hb_can2ipc_msg.length[1] = (uint8_t)(index & 0xff);
        hb_can2ipc_msg.reserved++;
    }
    else
    {
        printf("%s buffer full!\r\n", __func__);
    }
}

int IpcCanManager::hb_Ipc2can_datacheck(uint8_t *data)
{
    int32_t ret = 0;
    uint16_t header_length = 0;
    uint16_t recv_length = 0;
    uint16_t crc_value = 0;
    CAN2IPC_Msg_st *ipc2can_msg_ptr;

    ipc2can_msg_ptr = (CAN2IPC_Msg_st *)data;
    header_length = &ipc2can_msg_ptr->buff[0] - &ipc2can_msg_ptr->startFlag[0];
    recv_length = (ipc2can_msg_ptr->length[0] << 8) + ipc2can_msg_ptr->length[1];

    if (recv_length > IPC2CAN_MAX_DATA_LENGTH) {
        ret = -1;
    }

    for (int i = 0; i < header_length + recv_length; i++) {
        crc_value += data[i];
    }

    if (data[header_length + recv_length] != (crc_value >> 8) ||
        data[header_length + recv_length + 1] != (crc_value & 0xFF))
    {
        printf("%s failed\r\n", __func__);
        ret = -1;
    }

    return ret;
}

void IpcCanManager::hal_can_soc2can_data_analysis(const uint8_t *data, uint16_t length)
{
    CAN2IPC_CANFrame_st *ptr_canframe;
    uint32_t canid;
    uint8_t channel = 0;
    long long ts_in_ms = 0;
    struct timespec ts;

    ptr_canframe = (CAN2IPC_CANFrame_st *)(data);

    do
    {
        if (ptr_canframe->channel >= CAN_CONTROLLER_MAX_NUM)
        {
            ptr_canframe = (CAN2IPC_CANFrame_st *)(ptr_canframe->data + ptr_canframe->length);
            continue;
        }

        channel = ptr_canframe->channel;

        if (ptr_canframe->length > CAN_FRAME_BUFF_SZIE)
        {
            ptr_canframe = (CAN2IPC_CANFrame_st *)(ptr_canframe->data + ptr_canframe->length);
            continue;
        }

        ts_in_ms = ((uint64_t)(ptr_canframe->time_stamp[0]) << 56) +
                   ((uint64_t)(ptr_canframe->time_stamp[1]) << 48) +
                   ((uint64_t)(ptr_canframe->time_stamp[2]) << 40) +
                   ((uint64_t)(ptr_canframe->time_stamp[3]) << 32) +
                   ((uint32_t)(ptr_canframe->time_stamp[4]) << 24) +
                   ((uint32_t)(ptr_canframe->time_stamp[5]) << 16) +
                   (ptr_canframe->time_stamp[6] << 8) +
                   (ptr_canframe->time_stamp[7] << 0);

        canid = (ptr_canframe->id[0] << 24) +
                (ptr_canframe->id[1] << 16) +
                (ptr_canframe->id[2] << 8) +
                ptr_canframe->id[3];

        clock_gettime(clkid_, &ts);

        // printf("\n********************Start**********************\n");
        // printf("[Rcore ts: %lld, Acore ts: %ld] ControllerId: %d, CanId: %02x, FrameSize: %d\n",
        //        ts_in_ms, (ts.tv_sec * 1000 + ts.tv_nsec / 1000000), channel, canid, ptr_canframe->length);

        // for (uint8_t i = 0; i < ptr_canframe->length; i++) {
        //     printf("%02x ", ptr_canframe->data[i]);
        // }
        // printf("\n*********************End*********************\n");

        RosCanFrame ros_frame{};
        ros_frame.can_id = canid;
        ros_frame.channel = ptr_canframe->channel;
        ros_frame.dlc = ptr_canframe->length;
        memcpy(ros_frame.data, ptr_canframe->data, ros_frame.dlc);
        pushRxFrame(ros_frame);

        ptr_canframe = (CAN2IPC_CANFrame_st *)(ptr_canframe->data + ptr_canframe->length);
    } while ((&ptr_canframe->data[0] + ptr_canframe->length) <= (data + length));
}