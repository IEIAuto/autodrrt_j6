#pragma once

#include <rclcpp/rclcpp.hpp>
#include <unordered_map>

#include "interface/can_frame.hpp"
#include "interface/ipc_can_manager.hpp"

class RadarCanInterface
{
public:
    RadarCanInterface(rclcpp::Node& node, IpcCanManager& ipc);

    void handleRxFrame(const RosCanFrame& frame);

private:
    struct RadarTrackCache
    {
        bool has_60b{false};
        bool has_60d{false};

        uint32_t obj_id{0};

        double pos_x{0.0};
        double pos_y{0.0};
        double vel_x{0.0};
        double vel_y{0.0};

        double size_x{0.0};
        double size_y{0.0};

        rclcpp::Time stamp{0, 0, RCL_ROS_TIME};
    };
    
private:
    bool isRadarFrame(uint32_t can_id) const;
    void parseRawFrame(const RosCanFrame& frame);
    void handleObject60B(const RosCanFrame& frame);
    void handleObject60D(const RosCanFrame& frame);
    // void publishTrackIfReady(uint32_t obj_id);

private:
    rclcpp::Node& node_;
    IpcCanManager& ipc_;

    std::unordered_map<uint32_t, RadarTrackCache> track_cache_;
};

struct Radar_408_60b
{
	union
	{
		uint8_t D;
		struct
		{
			uint8_t Length : 4;
			uint8_t reserved : 4;
		} bit;
	} MsgLengh;

	union
	{
		uint32_t D;
		struct
		{
			uint32_t ID : 32;
		} bit;
	} MsgID;
	
	
	
	//--------用到的如下
	union
	{
		uint8_t D;
		struct
		{

			uint8_t obj_id : 8;

		} bit;
	} DATA0;

	union
	{
		uint16_t D;
		struct
		{
			uint16_t reserved : 3;
			uint16_t obj_long : 13;

		} bit;
	} DATA12;
	union
	{
		uint16_t D;
		struct
		{
			uint16_t obj_lat : 11;
			uint16_t reserved : 5;
		} bit;
	} DATA23;
	union
	{
		uint16_t D;
		struct
		{
			uint16_t reserved : 6;
			uint16_t obj_vlong : 10;

		} bit;
	} DATA45;

	union
	{
		uint16_t D;
		struct
		{
			uint16_t obj_dynprop : 3;//在C结构体中，如果一个位域A在另一个位域B之前定义，那么位域A将存储在比B小的位地址中
			uint16_t reserved1 : 2;
			uint16_t obj_vlat : 9;
			uint16_t reserved2 : 2;

		} bit;
	} DATA56;
	
   union
	{
		int16_t D;
		struct
		{
			int16_t rcs : 16;
		} bit;
	} DATA7;
};

struct Radar_408_60d
{
	union
	{
		uint8_t D;
		struct
		{
			uint8_t obj_id : 8;
		} bit;
	} DATA0;

	union
	{
		uint16_t D;
		struct
		{
			uint16_t reserved : 5;
			uint16_t obj_long : 11;
		} bit;
	} DATA12;

	union
	{
		uint16_t D;
		struct
		{
			uint16_t obj_class : 3;
			uint16_t reserved1 : 1;
			uint16_t obj_arelat : 9;
			uint16_t reserved2 : 3;
		} bit;
	} DATA23;

	union
	{
		uint16_t D;
		struct
		{
			uint16_t reserved : 6;
			uint16_t obj_orientationangle : 10;
		} bit;
	} DATA45;

	union
	{
		uint8_t D;
		struct
		{
			uint8_t obj_length : 8;
		} bit;
	} DATA6;
	
   union
	{
		uint8_t D;
		struct
		{
			int8_t obj_width : 8;
		} bit;
	} DATA7;
};
