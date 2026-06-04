#pragma once
#include <cstdint>
#include <vector>
#include <mutex>
#include "SerialPort.h"

// Modbus RTU 主站：组帧 + 串口事务（RS485 半双工：发完等待从机应答）
class ModbusMaster
{
public:
    explicit ModbusMaster(int responseTimeoutMs = 500, int postSendDelayUs = 2000);

    static std::vector<uint8_t> buildReadCoils(uint8_t slaveId, uint16_t startAddr, uint16_t quantity);
    static std::vector<uint8_t> buildReadHoldingRegisters(uint8_t slaveId, uint16_t startAddr, uint16_t quantity);
    static std::vector<uint8_t> buildWriteSingleRegister(uint8_t slaveId, uint16_t regAddr, uint16_t value);
    static std::vector<uint8_t> buildWriteMultipleRegisters(uint8_t slaveId, uint16_t startAddr,
                                                            const std::vector<uint16_t>& values);

    bool transactRtu(SerialPort& port, std::mutex& portMutex,
                     const std::vector<uint8_t>& request, std::vector<uint8_t>& response);

    void setResponseTimeoutMs(int ms) { m_responseTimeoutMs = ms; }
    void setPostSendDelayUs(int us) { m_postSendDelayUs = us; }

private:
    bool readRtuResponse(SerialPort& port, const std::vector<uint8_t>& request,
                         std::vector<uint8_t>& response);

    int m_responseTimeoutMs;
    int m_postSendDelayUs;
};
