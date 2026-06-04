#include "MqttParser.h"
#include "Logger.h"
#include <chrono>
#include <cstring>

int MqttParser::decodeRemainingLength(const std::vector<uint8_t>& buf, size_t& pos)
{
    int multiplier = 1;
    int value = 0;
    uint8_t encodedByte;

    do
    {
        if(pos >= buf.size()) return -1;
        encodedByte = buf[pos++];
        value += (encodedByte & 0x7F) * multiplier;
        multiplier *= 128;
        if(multiplier > 128*128*128) return -1;
    } while((encodedByte & 0x80) != 0);

    return value;
}

int MqttParser::parse(const std::vector<uint8_t>& input, std::vector<CollectData>& output)
{
    output.clear();
    m_recvBuffer.insert(m_recvBuffer.end(), input.begin(), input.end());
    uint64_t now = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()
    ).count();

    size_t pos = 0;
    while(pos < m_recvBuffer.size())
    {
        if(m_recvBuffer.size() - pos < 2) break;

        uint8_t fixedHeader = m_recvBuffer[pos++];
        uint8_t msgType = (fixedHeader >> 4) & 0x0F;
        size_t remainPos = pos;
        int remainingLen = decodeRemainingLength(m_recvBuffer, pos);

        if(remainingLen < 0 || m_recvBuffer.size() - pos < remainingLen)
        {
            pos = remainPos - 1;
            break;
        }

        // 仅解析PUBLISH报文
        if(msgType == 0x03)
        {
            size_t payloadPos = pos;
            // 可变头：主题名
            uint16_t topicLen = (m_recvBuffer[pos] << 8) | m_recvBuffer[pos+1];
            pos += 2;
            std::string topic(m_recvBuffer.begin() + pos, m_recvBuffer.begin() + pos + topicLen);
            pos += topicLen;

            // 报文标识符（QoS>0时存在）
            uint8_t qos = (fixedHeader >> 1) & 0x03;
            if(qos > 0) pos += 2;

            // 载荷
            std::vector<uint8_t> payload(m_recvBuffer.begin() + pos, m_recvBuffer.begin() + payloadPos + remainingLen);
            std::string payloadStr(payload.begin(), payload.end());

            // 解析数值数据
            try
            {
                double value = std::stod(payloadStr);
                CollectData data;
                data.timestamp = now;
                data.deviceAddr = "MQTT_Device";
                data.sensorType = topic;
                data.value = value;
                data.unit = "";
                data.isValid = true;
                output.push_back(data);
            }
            catch(...)
            {
                LOG_WARN("MQTT载荷解析失败，主题：%s，载荷：%s", topic.c_str(), payloadStr.c_str());
            }
        }

        pos = payloadPos + remainingLen;
    }

    if(pos > 0)
    {
        m_recvBuffer.erase(m_recvBuffer.begin(), m_recvBuffer.begin() + pos);
    }

    return output.size();
}