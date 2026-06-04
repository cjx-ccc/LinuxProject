#include "ModbusParser.h"
#include "ModbusCrc.h"
#include "Logger.h"
#include <chrono>

int ModbusParser::parse(const std::vector<uint8_t>& input, std::vector<CollectData>& output)
{
    output.clear();
    m_recvBuffer.insert(m_recvBuffer.end(), input.begin(), input.end());
    const uint64_t now = static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()).count());

    size_t pos = 0;
    while (pos < m_recvBuffer.size())
    {
        if (m_isTcp)
        {
            if (m_recvBuffer.size() - pos < 8)
            {
                break;
            }
            const uint16_t length = static_cast<uint16_t>((m_recvBuffer[pos + 4] << 8) | m_recvBuffer[pos + 5]);
            const size_t frameLen = 6 + length;
            if (m_recvBuffer.size() - pos < frameLen)
            {
                break;
            }

            const uint8_t slaveId = m_recvBuffer[pos + 6];
            const uint8_t funcCode = m_recvBuffer[pos + 7];
            appendCollectData(output, now, slaveId, funcCode, pos + 8, m_recvBuffer[pos + 8], m_isTcp);
            pos += frameLen;
        }
        else
        {
            if (m_recvBuffer.size() - pos < 5)
            {
                break;
            }
            const uint8_t slaveId = m_recvBuffer[pos];
            const uint8_t funcCode = m_recvBuffer[pos + 1];
            int frameLen = estimateRtuFrameLength(m_recvBuffer, pos);
            if (frameLen <= 0 || m_recvBuffer.size() - pos < static_cast<size_t>(frameLen))
            {
                break;
            }
            if (!modbusVerifyRtuCrc(&m_recvBuffer[pos], frameLen))
            {
                LOG_WARN("ModbusRTU CRC校验失败");
                ++pos;
                continue;
            }
            appendCollectData(output, now, slaveId, funcCode, pos + 2, m_recvBuffer[pos + 2], m_isTcp);
            pos += static_cast<size_t>(frameLen);
        }
    }

    if (pos > 0)
    {
        m_recvBuffer.erase(m_recvBuffer.begin(), m_recvBuffer.begin() + pos);
    }
    return static_cast<int>(output.size());
}

int ModbusParser::estimateRtuFrameLength(const std::vector<uint8_t>& buf, size_t pos)
{
    if (buf.size() - pos < 3)
    {
        return -1;
    }
    const uint8_t func = buf[pos + 1];
    if (func & 0x80)
    {
        return 5;
    }
    if (func == 0x01 || func == 0x02 || func == 0x03 || func == 0x04)
    {
        return 3 + buf[pos + 2] + 2;
    }
    if (func == 0x05 || func == 0x06)
    {
        return 8;
    }
    if (func == 0x0F || func == 0x10)
    {
        return 8;
    }
    return -1;
}

void ModbusParser::appendCollectData(std::vector<CollectData>& output, uint64_t now,
                                     uint8_t slaveId, uint8_t funcCode, size_t dataIndex,
                                     uint8_t byteCountOrFirst, bool isTcp)
{
  (void)isTcp;
    if (funcCode == 0x03 || funcCode == 0x04)
    {
        const uint8_t byteCount = byteCountOrFirst;
        for (int i = 0; i < byteCount / 2; ++i)
        {
            const size_t idx = dataIndex + 1 + static_cast<size_t>(i) * 2;
            if (idx + 1 >= m_recvBuffer.size())
            {
                break;
            }
            const uint16_t regValue = static_cast<uint16_t>((m_recvBuffer[idx] << 8) | m_recvBuffer[idx + 1]);
            CollectData data;
            data.timestamp = now;
            data.deviceAddr = (m_isTcp ? "ModbusTCP_" : "ModbusRTU_") + std::to_string(slaveId);
            data.sensorType = "Reg_" + std::to_string(i);
            data.value = regValue;
            data.unit = "";
            data.isValid = true;
            output.push_back(data);
        }
    }
    else if (funcCode == 0x01 || funcCode == 0x02)
    {
        const uint8_t byteCount = byteCountOrFirst;
        CollectData data;
        data.timestamp = now;
        data.deviceAddr = (m_isTcp ? "ModbusTCP_" : "ModbusRTU_") + std::to_string(slaveId);
        data.sensorType = "Coils";
        data.value = byteCount;
        data.unit = "bytes";
        data.isValid = true;
        output.push_back(data);
    }
    else
    {
        LOG_DEBUG("Modbus解析跳过功能码 0x%02X", funcCode);
    }
}
