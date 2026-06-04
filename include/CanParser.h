#pragma once
#include "IParser.h"
#include "CanBus.h"
#include <vector>

// 将 CAN 帧解析为采集点；支持按 ID 映射传感器类型
class CanParser : public IParser
{
public:
    int parse(const std::vector<uint8_t>& input, std::vector<CollectData>& output) override;
    int parseFrame(const CanFrameMsg& frame, std::vector<CollectData>& output);
    std::string getProtocolType() const override { return "CAN"; }

    // 单帧二进制打包格式（用于缓冲队列）：见 CanParser.cpp 注释
    static std::vector<uint8_t> packFrame(const CanFrameMsg& frame);
    static bool unpackFrame(const std::vector<uint8_t>& input, CanFrameMsg& frame);

private:
    double decodePayload(const CanFrameMsg& frame) const;
};
