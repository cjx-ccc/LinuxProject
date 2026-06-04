#include "ModbusBridge.h"
#include "ModbusTcpCodec.h"
#include "ModbusCrc.h"
#include "Logger.h"

ModbusBridge::ModbusBridge() : m_serialMutex(nullptr) {}

void ModbusBridge::configure(int responseTimeoutMs, int postSendDelayUs)
{
    m_master.setResponseTimeoutMs(responseTimeoutMs);
    m_master.setPostSendDelayUs(postSendDelayUs);
}

void ModbusBridge::attach(const std::shared_ptr<TcpServer>& server,
                          const std::shared_ptr<SerialPort>& serial,
                          std::mutex* serialMutex)
{
    m_server = server;
    m_serial = serial;
    m_serialMutex = serialMutex;
    if (!m_server)
    {
        return;
    }

    m_server->setMessageCallback([this](const std::shared_ptr<TcpConnection>& conn, Buffer* buf) {
        return onTcpMessage(conn, buf);
    });
    LOG_INFO("Modbus TCP<->RTU 网桥已挂载到 TcpServer");
}

bool ModbusBridge::forwardTcpToRtu(const std::vector<uint8_t>& tcpFrame, std::vector<uint8_t>& tcpResponse)
{
    tcpResponse.clear();
    if (!m_serial || !m_serialMutex || tcpFrame.size() < 8)
    {
        return false;
    }

    size_t consumed = 0;
    uint16_t transId = 0;
    std::vector<uint8_t> pdu;
    if (!ModbusTcpCodec::extractFrame(tcpFrame.data(), tcpFrame.size(), consumed, transId, pdu)
        || pdu.empty())
    {
        return false;
    }

    std::vector<uint8_t> rtuReq(pdu.begin(), pdu.end());
    modbusAppendCrc(rtuReq);

    std::vector<uint8_t> rtuResp;
    if (!m_master.transactRtu(*m_serial, *m_serialMutex, rtuReq, rtuResp))
    {
        return false;
    }

    tcpResponse = ModbusTcpCodec::rtuResponseToTcp(transId, rtuResp);
    return !tcpResponse.empty();
}

bool ModbusBridge::onTcpMessage(const std::shared_ptr<TcpConnection>& conn, Buffer* buf)
{
    if (!m_serial || !m_serialMutex)
    {
        return false;
    }

    bool handled = false;
    while (buf->readableBytes() >= 8)
    {
        size_t consumed = 0;
        uint16_t transId = 0;
        std::vector<uint8_t> pdu;
        if (!ModbusTcpCodec::extractFrame(reinterpret_cast<const uint8_t*>(buf->peek()),
                                         buf->readableBytes(), consumed, transId, pdu))
        {
            return handled;
        }

        std::vector<uint8_t> tcpFrame(buf->peek(), buf->peek() + consumed);
        std::vector<uint8_t> tcpResp;
        if (forwardTcpToRtu(tcpFrame, tcpResp))
        {
            conn->send(tcpResp.data(), tcpResp.size());
            LOG_DEBUG("Modbus网桥转发成功 fd=%d 请求=%zu 响应=%zu",
                      conn->fd(), tcpFrame.size(), tcpResp.size());
        }
        else
        {
            LOG_WARN("Modbus网桥转发失败 fd=%d", conn->fd());
        }

        buf->retrieve(consumed);
        handled = true;
    }
    return handled;
}
