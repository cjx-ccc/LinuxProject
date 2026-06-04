#include "CanParser.h"
#include <chrono>
#include <cstring>

// 打包格式: [ext:1][dlc:1][id:4 BE][data:dlc]
std::vector<uint8_t> CanParser::packFrame(const CanFrameMsg& frame)
{
    std::vector<uint8_t> out;
    out.reserve(6 + frame.dlc);
    out.push_back(frame.extended ? 1 : 0);
    out.push_back(frame.dlc);
    out.push_back(static_cast<uint8_t>((frame.canId >> 24) & 0xFF));
    out.push_back(static_cast<uint8_t>((frame.canId >> 16) & 0xFF));
    out.push_back(static_cast<uint8_t>((frame.canId >> 8) & 0xFF));
    out.push_back(static_cast<uint8_t>(frame.canId & 0xFF));
    out.insert(out.end(), frame.data, frame.data + frame.dlc);
    return out;
}

bool CanParser::unpackFrame(const std::vector<uint8_t>& input, CanFrameMsg& frame)
{
    if (input.size() < 6)
    {
        return false;
    }
    frame.extended = input[0] != 0;
    frame.dlc = input[1];
    if (input.size() < 6u + frame.dlc)
    {
        return false;
    }
    frame.canId = (static_cast<uint32_t>(input[2]) << 24)
                | (static_cast<uint32_t>(input[3]) << 16)
                | (static_cast<uint32_t>(input[4]) << 8)
                | static_cast<uint32_t>(input[5]);
    std::memcpy(frame.data, input.data() + 6, frame.dlc);
    return true;
}

double CanParser::decodePayload(const CanFrameMsg& frame) const
{
    if (frame.dlc >= 2)
    {
        const uint16_t raw = static_cast<uint16_t>((frame.data[0] << 8) | frame.data[1]);
        return static_cast<double>(raw);
    }
    if (frame.dlc >= 1)
    {
        return static_cast<double>(frame.data[0]);
    }
    return 0.0;
}

int CanParser::parseFrame(const CanFrameMsg& frame, std::vector<CollectData>& output)
{
    const uint64_t now = static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()).count());

    CollectData data;
    data.timestamp = now;
    data.deviceAddr = frame.extended
        ? ("CAN_EXT_" + std::to_string(frame.canId))
        : ("CAN_" + std::to_string(frame.canId));
    data.sensorType = "CAN_Payload";
    data.value = decodePayload(frame);
    data.unit = "";
    data.isValid = !frame.rtr;
    output.push_back(data);
    return 1;
}

int CanParser::parse(const std::vector<uint8_t>& input, std::vector<CollectData>& output)
{
    CanFrameMsg frame;
    if (!unpackFrame(input, frame))
    {
        return 0;
    }
    return parseFrame(frame, output);
}
