#include "CanBus.h"
#include "Logger.h"
#include <cstring>
#include <cerrno>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/ioctl.h>
#include <net/if.h>

#ifdef __linux__
#include <linux/can.h>
#include <linux/can/raw.h>
#endif

CanBus::CanBus() : m_sockFd(-1), m_canFdEnabled(false) {}

CanBus::~CanBus()
{
    close();
}

bool CanBus::open(const std::string& ifname, bool enableCanFd)
{
    close();
    m_ifname = ifname;
    m_canFdEnabled = enableCanFd;

#ifndef __linux__
    m_lastError = "SocketCAN 仅支持 Linux";
    LOG_ERROR("%s", m_lastError.c_str());
    return false;
#else
    m_sockFd = socket(PF_CAN, SOCK_RAW, CAN_RAW);
    if (m_sockFd < 0)
    {
        m_lastError = std::string("socket(PF_CAN) failed: ") + strerror(errno);
        LOG_ERROR("%s", m_lastError.c_str());
        return false;
    }

    if (enableCanFd)
    {
        int enable = 1;
        if (setsockopt(m_sockFd, SOL_CAN_RAW, CAN_RAW_FD_FRAMES, &enable, sizeof(enable)) < 0)
        {
            LOG_WARN("CANFD 未启用(接口可能不支持): %s", strerror(errno));
            m_canFdEnabled = false;
        }
    }

    struct ifreq ifr;
    std::memset(&ifr, 0, sizeof(ifr));
    std::strncpy(ifr.ifr_name, ifname.c_str(), IFNAMSIZ - 1);
    if (ioctl(m_sockFd, SIOCGIFINDEX, &ifr) < 0)
    {
        m_lastError = std::string("ioctl SIOCGIFINDEX failed: ") + strerror(errno);
        LOG_ERROR("%s", m_lastError.c_str());
        ::close(m_sockFd);
        m_sockFd = -1;
        return false;
    }

    struct sockaddr_can addr;
    std::memset(&addr, 0, sizeof(addr));
    addr.can_family = AF_CAN;
    addr.can_ifindex = ifr.ifr_ifindex;
    if (bind(m_sockFd, reinterpret_cast<struct sockaddr*>(&addr), sizeof(addr)) < 0)
    {
        m_lastError = std::string("bind CAN failed: ") + strerror(errno);
        LOG_ERROR("%s", m_lastError.c_str());
        ::close(m_sockFd);
        m_sockFd = -1;
        return false;
    }

    m_isOpen.store(true);
    LOG_INFO("SocketCAN 打开成功 if=%s canfd=%d", ifname.c_str(), m_canFdEnabled ? 1 : 0);
    return true;
#endif
}

void CanBus::close()
{
    if (m_sockFd >= 0)
    {
        ::close(m_sockFd);
        m_sockFd = -1;
    }
    m_isOpen.store(false);
}

bool CanBus::sendFrame(const CanFrameMsg& frame)
{
#ifndef __linux__
    (void)frame;
    return false;
#else
    if (!m_isOpen.load() || m_sockFd < 0)
    {
        return false;
    }

    if (m_canFdEnabled)
    {
        struct canfd_frame cf{};
        cf.can_id = frame.canId;
        if (frame.extended)
        {
            cf.can_id |= CAN_EFF_FLAG;
        }
        if (frame.rtr)
        {
            cf.can_id |= CAN_RTR_FLAG;
        }
        cf.len = frame.dlc > 64 ? 64 : frame.dlc;
        std::memcpy(cf.data, frame.data, cf.len);
        const int n = write(m_sockFd, &cf, sizeof(cf));
        return n == static_cast<int>(sizeof(cf));
    }

    struct can_frame cf{};
    cf.can_id = frame.canId;
    if (frame.extended)
    {
        cf.can_id |= CAN_EFF_FLAG;
    }
    if (frame.rtr)
    {
        cf.can_id |= CAN_RTR_FLAG;
    }
    cf.can_dlc = frame.dlc > 8 ? 8 : frame.dlc;
    std::memcpy(cf.data, frame.data, cf.can_dlc);
    const int n = write(m_sockFd, &cf, sizeof(cf));
    return n == static_cast<int>(sizeof(cf));
#endif
}

bool CanBus::recvFrame(CanFrameMsg& frame, int timeoutMs)
{
#ifndef __linux__
    (void)frame;
    (void)timeoutMs;
    return false;
#else
    if (!m_isOpen.load() || m_sockFd < 0)
    {
        return false;
    }

    if (timeoutMs > 0)
    {
        struct timeval tv;
        tv.tv_sec = timeoutMs / 1000;
        tv.tv_usec = (timeoutMs % 1000) * 1000;
        setsockopt(m_sockFd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    }

    if (m_canFdEnabled)
    {
        struct canfd_frame cf{};
        const int n = read(m_sockFd, &cf, sizeof(cf));
        if (n < static_cast<int>(sizeof(struct canfd_frame)))
        {
            return false;
        }
        frame.canId = cf.can_id & CAN_EFF_MASK;
        frame.extended = (cf.can_id & CAN_EFF_FLAG) != 0;
        frame.rtr = (cf.can_id & CAN_RTR_FLAG) != 0;
        frame.fdFrame = true;
        frame.dlc = cf.len;
        std::memcpy(frame.data, cf.data, cf.len);
        return true;
    }

    struct can_frame cf{};
    const int n = read(m_sockFd, &cf, sizeof(cf));
    if (n < static_cast<int>(sizeof(struct can_frame)))
    {
        return false;
    }
    frame.canId = cf.can_id & CAN_SFF_MASK;
    if (cf.can_id & CAN_EFF_FLAG)
    {
        frame.canId = cf.can_id & CAN_EFF_MASK;
        frame.extended = true;
    }
    frame.rtr = (cf.can_id & CAN_RTR_FLAG) != 0;
    frame.fdFrame = false;
    frame.dlc = cf.can_dlc;
    std::memcpy(frame.data, cf.data, cf.can_dlc);
    return true;
#endif
}
