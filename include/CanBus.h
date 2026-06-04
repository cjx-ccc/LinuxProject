#pragma once
#include <string>
#include <vector>
#include <cstdint>
#include <atomic>

// Linux SocketCAN 帧（标准帧 / 扩展帧，CANFD 数据段最多 64 字节）
struct CanFrameMsg
{
    uint32_t canId = 0;
    bool extended = false;
    bool rtr = false;
    bool fdFrame = false;
    uint8_t dlc = 0;
    uint8_t data[64]{};
};

class CanBus
{
public:
    CanBus();
    ~CanBus();

    bool open(const std::string& ifname, bool enableCanFd = false);
    void close();
    bool isOpen() const { return m_isOpen.load(); }

    bool sendFrame(const CanFrameMsg& frame);
    bool recvFrame(CanFrameMsg& frame, int timeoutMs = 100);

    std::string getInterface() const { return m_ifname; }
    std::string getLastError() const { return m_lastError; }

private:
    int m_sockFd;
    std::string m_ifname;
    std::string m_lastError;
    bool m_canFdEnabled;
    std::atomic<bool> m_isOpen{false};
};
