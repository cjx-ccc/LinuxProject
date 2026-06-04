#pragma once
#include "IParser.h"
#include <vector>
#include <cstdint>

class ModbusParser : public IParser
{
public:
    explicit ModbusParser(bool isTcp = false) : m_isTcp(isTcp) {}
    int parse(const std::vector<uint8_t>& input, std::vector<CollectData>& output) override;
    std::string getProtocolType() const override { return m_isTcp ? "ModbusTCP" : "ModbusRTU"; }

private:
    static int estimateRtuFrameLength(const std::vector<uint8_t>& buf, size_t pos);
    void appendCollectData(std::vector<CollectData>& output, uint64_t now,
                           uint8_t slaveId, uint8_t funcCode, size_t dataIndex,
                           uint8_t byteCountOrFirst, bool isTcp);

    bool m_isTcp;
    std::vector<uint8_t> m_recvBuffer;
};
