#include "ModbusCrc.h"

uint16_t modbusCrc16(const uint8_t* data, int len)
{
    uint16_t crc = 0xFFFF;
    for (int i = 0; i < len; ++i)
    {
        crc ^= data[i];
        for (int j = 0; j < 8; ++j)
        {
            if (crc & 0x0001)
            {
                crc = static_cast<uint16_t>((crc >> 1) ^ 0xA001);
            }
            else
            {
                crc >>= 1;
            }
        }
    }
    return crc;
}

void modbusAppendCrc(std::vector<uint8_t>& frame)
{
    const uint16_t crc = modbusCrc16(frame.data(), static_cast<int>(frame.size()));
    frame.push_back(static_cast<uint8_t>(crc & 0xFF));
    frame.push_back(static_cast<uint8_t>((crc >> 8) & 0xFF));
}

bool modbusVerifyRtuCrc(const uint8_t* frame, int len)
{
    if (len < 4)
    {
        return false;
    }
    const uint16_t recv = static_cast<uint16_t>(frame[len - 2])
                        | (static_cast<uint16_t>(frame[len - 1]) << 8);
    const uint16_t calc = modbusCrc16(frame, len - 2);
    return recv == calc;
}
