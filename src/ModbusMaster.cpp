#include "ModbusMaster.h"
#include "ModbusCrc.h"
#include "Logger.h"
#include <chrono>
#include <cstring>
#include <thread>
#include <unistd.h>

ModbusMaster::ModbusMaster(int responseTimeoutMs, int postSendDelayUs)
    : m_responseTimeoutMs(responseTimeoutMs), m_postSendDelayUs(postSendDelayUs) {}

std::vector<uint8_t> ModbusMaster::buildReadCoils(uint8_t slaveId, uint16_t startAddr, uint16_t quantity)
{
    std::vector<uint8_t> frame = {
        slaveId, 0x01,
        static_cast<uint8_t>((startAddr >> 8) & 0xFF), static_cast<uint8_t>(startAddr & 0xFF),
        static_cast<uint8_t>((quantity >> 8) & 0xFF), static_cast<uint8_t>(quantity & 0xFF)
    };
    modbusAppendCrc(frame);
    return frame;
}

std::vector<uint8_t> ModbusMaster::buildReadHoldingRegisters(uint8_t slaveId, uint16_t startAddr, uint16_t quantity)
{
    std::vector<uint8_t> frame = {
        slaveId, 0x03,
        static_cast<uint8_t>((startAddr >> 8) & 0xFF), static_cast<uint8_t>(startAddr & 0xFF),
        static_cast<uint8_t>((quantity >> 8) & 0xFF), static_cast<uint8_t>(quantity & 0xFF)
    };
    modbusAppendCrc(frame);
    return frame;
}

std::vector<uint8_t> ModbusMaster::buildWriteSingleRegister(uint8_t slaveId, uint16_t regAddr, uint16_t value)
{
    std::vector<uint8_t> frame = {
        slaveId, 0x06,
        static_cast<uint8_t>((regAddr >> 8) & 0xFF), static_cast<uint8_t>(regAddr & 0xFF),
        static_cast<uint8_t>((value >> 8) & 0xFF), static_cast<uint8_t>(value & 0xFF)
    };
    modbusAppendCrc(frame);
    return frame;
}

std::vector<uint8_t> ModbusMaster::buildWriteMultipleRegisters(uint8_t slaveId, uint16_t startAddr,
                                                               const std::vector<uint16_t>& values)
{
    const uint8_t byteCount = static_cast<uint8_t>(values.size() * 2);
    std::vector<uint8_t> frame = {
        slaveId, 0x10,
        static_cast<uint8_t>((startAddr >> 8) & 0xFF), static_cast<uint8_t>(startAddr & 0xFF),
        static_cast<uint8_t>((values.size() >> 8) & 0xFF), static_cast<uint8_t>(values.size() & 0xFF),
        byteCount
    };
    for (uint16_t v : values)
    {
        frame.push_back(static_cast<uint8_t>((v >> 8) & 0xFF));
        frame.push_back(static_cast<uint8_t>(v & 0xFF));
    }
    modbusAppendCrc(frame);
    return frame;
}

bool ModbusMaster::transactRtu(SerialPort& port, std::mutex& portMutex,
                               const std::vector<uint8_t>& request, std::vector<uint8_t>& response)
{
    std::lock_guard<std::mutex> lock(portMutex);
    if (!port.isOpen() || request.size() < 4)
    {
        return false;
    }

    if (port.sendData(request.data(), static_cast<int>(request.size())) < 0)
    {
        LOG_ERROR("Modbus RTU 发送失败");
        return false;
    }

    if (m_postSendDelayUs > 0)
    {
        usleep(static_cast<useconds_t>(m_postSendDelayUs));
    }

    return readRtuResponse(port, request, response);
}

bool ModbusMaster::readRtuResponse(SerialPort& port, const std::vector<uint8_t>& request,
                                   std::vector<uint8_t>& response)
{
    response.clear();
    std::vector<uint8_t> acc;
    acc.reserve(256);

    const auto deadline = std::chrono::steady_clock::now()
                        + std::chrono::milliseconds(m_responseTimeoutMs);
    uint8_t buf[256];

    while (std::chrono::steady_clock::now() < deadline)
    {
        const int n = port.readData(buf, sizeof(buf));
        if (n > 0)
        {
            acc.insert(acc.end(), buf, buf + n);

            for (size_t i = 0; i + 4 <= acc.size(); ++i)
            {
                if (acc[i] != request[0])
                {
                    continue;
                }
                const uint8_t func = acc[i + 1];
                int frameLen = 0;

                if (func & 0x80)
                {
                    frameLen = 5;
                }
                else if (func == 0x01 || func == 0x02 || func == 0x03 || func == 0x04)
                {
                    if (i + 2 >= acc.size())
                    {
                        break;
                    }
                    frameLen = 3 + acc[i + 2] + 2;
                }
                else if (func == 0x05 || func == 0x06)
                {
                    frameLen = 8;
                }
                else if (func == 0x0F || func == 0x10)
                {
                    frameLen = 8;
                }
                else
                {
                    continue;
                }

                if (frameLen > 0 && i + static_cast<size_t>(frameLen) <= acc.size())
                {
                    if (modbusVerifyRtuCrc(acc.data() + i, frameLen))
                    {
                        response.assign(acc.begin() + i, acc.begin() + i + frameLen);
                        return true;
                    }
                }
            }

            if (acc.size() > 512)
            {
                acc.erase(acc.begin(), acc.begin() + (acc.size() - 256));
            }
        }
        else
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
    }

    LOG_WARN("Modbus RTU 响应超时 slave=0x%02X func=0x%02X", request[0], request[1]);
    return false;
}
