#pragma once
#include "IParser.h"

class ModbusParser : public IParser
{
public:
    ModbusParser(bool isTcp = false) : m_isTcp(isTcp) {}
    int parse(const std::vector<uint8_t>& input, std::vector<CollectData>& output) override;
    std::string getProtocolType() const override { return m_isTcp ? "ModbusTCP" : "ModbusRTU"; }

private:
    uint16_t calcCRC16(const uint8_t* data, int len);
    bool m_isTcp; // true=ModbusTCP, false=ModbusRTU
    std::vector<uint8_t> m_recvBuffer; // 接收缓存，解决粘包
};