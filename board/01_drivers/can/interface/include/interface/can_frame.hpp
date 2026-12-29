#pragma once

#include <cstdint>
#include <cstring>

struct RosCanFrame
{
    uint32_t can_id{0};
    uint8_t dlc{0};
    uint8_t data[64]{0};
    uint8_t channel{0};

    void clear()
    {
        can_id = 0;
        dlc = 0;
        channel = 0;
        std::memset(data, 0, sizeof(data));
    }
};