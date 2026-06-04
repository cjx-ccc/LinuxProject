#include "ModbusTcpCodec.h"
#include "ModbusCrc.h"

bool ModbusTcpCodec::extractFrame(const uint8_t* data, size_t len, size_t& consumed,
                                  uint16_t& transactionId, std::vector<uint8_t>& pdu)
{
    consumed = 0;
    pdu.clear();
    if (len < 8)
    {
        return false;
    }

    transactionId = static_cast<uint16_t>((data[0] << 8) | data[1]);
    const uint16_t protocolId = static_cast<uint16_t>((data[2] << 8) | data[3]);
    const uint16_t length = static_cast<uint16_t>((data[4] << 8) | data[5]);

    if (protocolId != 0 || length < 2)
    {
        return false;
    }

    const size_t frameLen = 6 + length;
    if (len < frameLen)
    {
        return false;
    }

    pdu.assign(data + 6, data + frameLen);
    consumed = frameLen;
    return true;
}

std::vector<uint8_t> ModbusTcpCodec::buildResponse(uint16_t transactionId, const uint8_t* pdu, size_t pduLen)
{
    std::vector<uint8_t> out;
    out.reserve(6 + pduLen);
    out.push_back(static_cast<uint8_t>((transactionId >> 8) & 0xFF));
    out.push_back(static_cast<uint8_t>(transactionId & 0xFF));
    out.push_back(0);
    out.push_back(0);
    out.push_back(static_cast<uint8_t>((pduLen >> 8) & 0xFF));
    out.push_back(static_cast<uint8_t>(pduLen & 0xFF));
    out.insert(out.end(), pdu, pdu + pduLen);
    return out;
}

std::vector<uint8_t> ModbusTcpCodec::buildResponse(uint16_t transactionId, const std::vector<uint8_t>& pdu)
{
    return buildResponse(transactionId, pdu.data(), pdu.size());
}

std::vector<uint8_t> ModbusTcpCodec::rtuResponseToTcp(uint16_t transactionId, const std::vector<uint8_t>& rtuResp)
{
    if (rtuResp.size() < 4 || !modbusVerifyRtuCrc(rtuResp.data(), static_cast<int>(rtuResp.size())))
    {
        return {};
    }
    const size_t pduLen = rtuResp.size() - 2;
    return buildResponse(transactionId, rtuResp.data(), pduLen);
}
