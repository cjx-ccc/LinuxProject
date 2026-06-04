#pragma once
#include <memory>
#include <mutex>
#include "TcpServer.h"
#include "SerialPort.h"
#include "ModbusMaster.h"

// Modbus TCP 服务端请求 -> RS485/RTU 串口 -> 响应回写 TCP 客户端
class ModbusBridge
{
public:
    ModbusBridge();

    void configure(int responseTimeoutMs, int postSendDelayUs);
    void attach(const std::shared_ptr<TcpServer>& server,
                const std::shared_ptr<SerialPort>& serial,
                std::mutex* serialMutex);

    bool forwardTcpToRtu(const std::vector<uint8_t>& tcpFrame, std::vector<uint8_t>& tcpResponse);

private:
    bool onTcpMessage(const std::shared_ptr<TcpConnection>& conn, Buffer* buf);

    std::shared_ptr<TcpServer> m_server;
    std::shared_ptr<SerialPort> m_serial;
    std::mutex* m_serialMutex;
    ModbusMaster m_master;
};
