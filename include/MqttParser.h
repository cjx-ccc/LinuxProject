#pragma once
#include "IParser.h"

class MqttParser : public IParser
{
public:
    int parse(const std::vector<uint8_t>& input, std::vector<CollectData>& output) override;
    std::string getProtocolType() const override { return "MQTT"; }

private:
    int decodeRemainingLength(const std::vector<uint8_t>& buf, size_t& pos);
    std::vector<uint8_t> m_recvBuffer;
};