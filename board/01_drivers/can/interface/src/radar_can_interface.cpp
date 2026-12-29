#include "interface/radar_can_interface.hpp"
#include "interface/can_channel_def.hpp"

Radar_408_60b radar_60b = {0,0,0,0,0,0,0};//dbc结构体
Radar_408_60d radar_60d = {0,0,0,0,0,0};

RadarCanInterface::RadarCanInterface(rclcpp::Node& node, IpcCanManager& ipc)
: node_(node), ipc_(ipc)
{
}

void RadarCanInterface::handleRxFrame(const RosCanFrame& frame)
{
    if (frame.channel != can_channel::RADAR) {
        return;
    }

    if(frame.dlc < 8){
        return;
    }

    if (!isRadarFrame(frame.can_id)) {
        return;
    }

    // parseRawFrame(frame);

    switch (frame.can_id)
    {
    case 0x60b:
        handleObject60B(frame);
        break;
    
    case 0x60d:
        handleObject60D(frame);
        break;
    default:
        break;
    }
}

bool RadarCanInterface::isRadarFrame(uint32_t can_id) const
{
    // (void)can_id;
    // return true;  // 先全部接收，DBC/ID表后续再细分
    return(can_id == 0x60b || can_id == 0x60d);
}

void RadarCanInterface::parseRawFrame(const RosCanFrame& frame)
{
    RCLCPP_INFO_THROTTLE(
        node_.get_logger(),
        *node_.get_clock(),
        1000,
        "[RADAR RAW] channel=%u can_id=0x%X dlc=%u",
        frame.channel,
        frame.can_id,
        frame.dlc);
    
}

void RadarCanInterface::handleObject60B(const RosCanFrame& frame)
{
    radar_60b.DATA0.D  = frame.data[0];
    radar_60b.DATA12.D = (frame.data[1] << 8) + frame.data[2];
    radar_60b.DATA23.D = (frame.data[2] << 8) + frame.data[3];
    radar_60b.DATA45.D = (frame.data[4] << 8) + frame.data[5];
    radar_60b.DATA56.D = (frame.data[5] << 8) + frame.data[6];

    double position_x = radar_60b.DATA12.bit.obj_long*0.2 - 500;
    double position_y = radar_60b.DATA23.bit.obj_lat*0.2 - 204.6;
    double velocity_x = radar_60b.DATA45.bit.obj_vlong*0.25 - 128;
    double velocity_y = radar_60b.DATA56.bit.obj_vlat*0.25 - 64;

}

void RadarCanInterface::handleObject60D(const RosCanFrame& frame)
{
    radar_60d.DATA0.D = frame.data[0];
    radar_60d.DATA12.D = (frame.data[1] << 8) + frame.data[2];
    radar_60d.DATA23.D = (frame.data[2] << 8) + frame.data[3];
    radar_60d.DATA45.D = (frame.data[4] << 8) + frame.data[5];
    radar_60d.DATA6.D = frame.data[6];
    radar_60d.DATA7.D = frame.data[7];

    // uuid = radar_60d.DATA0.bit.obj_id;
    double size_x = radar_60d.DATA7.bit.obj_width*0.2;
    double size_y = radar_60d.DATA6.bit.obj_length*0.2;
}