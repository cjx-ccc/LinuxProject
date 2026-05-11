#pragma once
#include <vector>
#include <string>
#include <cstdint>

// 通用采集数据结构体
struct CollectData
{
    uint64_t timestamp;      // 时间戳(ms)
    std::string deviceAddr;  // 设备地址/标识
    std::string sensorType;  // 传感器类型
    double value;            // 采集值
    std::string unit;        // 单位
    bool isValid;            // 数据有效性
};

class IParser
{
public:
    virtual ~IParser() = default;
    // 协议解析接口：输入字节流，输出解析后的数据列表
    virtual int parse(const std::vector<uint8_t>& input, std::vector<CollectData>& output) = 0;
    // 获取协议类型
    virtual std::string getProtocolType() const = 0;
};