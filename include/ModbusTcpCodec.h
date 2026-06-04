#pragma once
#include <cstdint>
#include <vector>

// Modbus TCP MBAP 编解码
class ModbusTcpCodec
{
public:
    // 从缓冲区提取一帧完整 Modbus TCP；成功则 consumed 为消耗字节数，pdu 为 UnitId+PDU（不含 MBAP）
    static bool extractFrame(const uint8_t* data, size_t len, size_t& consumed,
                             uint16_t& transactionId, std::vector<uint8_t>& pdu);

    // pdu = UnitId + Function + Data（与 RTU 帧除 CRC 外相同）
    static std::vector<uint8_t> buildResponse(uint16_t transactionId, const uint8_t* pdu, size_t pduLen);
    static std::vector<uint8_t> buildResponse(uint16_t transactionId, const std::vector<uint8_t>& pdu);

    // RTU 响应（含 CRC）-> Modbus TCP 响应
    static std::vector<uint8_t> rtuResponseToTcp(uint16_t transactionId, const std::vector<uint8_t>& rtuResp);
};
