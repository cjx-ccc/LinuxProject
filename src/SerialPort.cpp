#include "SerialPort.h"
#include <fcntl.h>
#include <unistd.h>
#include <cstring>
#include <stdio.h>
#include <errno.h>

SerialPort::SerialPort(const std::string& devPath, int baudRate)
    : m_devPath(devPath), m_baudRate(baudRate) {}

void SerialPort::setLineConfig(int dataBits, char parity, int stopBits)
{
    m_dataBits = dataBits;
    m_parity = parity;
    m_stopBits = stopBits;
}

SerialPort::~SerialPort()
{
    closePort();
}

speed_t SerialPort::getBaudRateMacro(int baudRate)
{
    switch(baudRate)
    {
        case 9600: return B9600;
        case 19200: return B19200;
        case 38400: return B38400;
        case 57600: return B57600;
        case 115200: return B115200;
        case 921600: return B921600;
        default: return B115200;
    }
}

bool SerialPort::configPort(int baudRate, int dataBits, char parity, int stopBits)
{
    struct termios options;
    if(tcgetattr(m_fd, &options) != 0)
    {
        m_lastError = "tcgetattr failed: " + std::string(strerror(errno));
        return false;
    }

    cfsetispeed(&options, getBaudRateMacro(baudRate));
    cfsetospeed(&options, getBaudRateMacro(baudRate));
    cfmakeraw(&options); // 原始模式，解决粘包乱码

    // 数据位
    options.c_cflag &= ~CSIZE;
    options.c_cflag |= (dataBits == 7) ? CS7 : CS8;

    // 校验位
    switch(parity)
    {
        case 'N':
            options.c_cflag &= ~PARENB;
            options.c_iflag &= ~INPCK;
            break;
        case 'O':
            options.c_cflag |= (PARENB | PARODD);
            options.c_iflag |= INPCK;
            break;
        case 'E':
            options.c_cflag |= PARENB;
            options.c_cflag &= ~PARODD;
            options.c_iflag |= INPCK;
            break;
        default:
            options.c_cflag &= ~PARENB;
            options.c_iflag &= ~INPCK;
            break;
    }

    // 停止位
    options.c_cflag = (stopBits == 2) ? (options.c_cflag | CSTOPB) : (options.c_cflag & ~CSTOPB);

    // 非阻塞读取超时：100ms
    options.c_cc[VTIME] = 1;
    options.c_cc[VMIN] = 0;

    tcflush(m_fd, TCIOFLUSH);
    if(tcsetattr(m_fd, TCSANOW, &options) != 0)
    {
        m_lastError = "tcsetattr failed: " + std::string(strerror(errno));
        return false;
    }
    return true;
}

bool SerialPort::openPort()
{
    if(m_isOpen.load()) closePort();

    m_fd = open(m_devPath.c_str(), O_RDWR | O_NOCTTY | O_NONBLOCK);
    if(m_fd < 0)
    {
        m_lastError = "open serial failed: " + std::string(strerror(errno));
        return false;
    }

    if(!configPort(m_baudRate, m_dataBits, m_parity, m_stopBits))
    {
        close(m_fd);
        m_fd = -1;
        return false;
    }

    m_isOpen.store(true);
    return true;
}

void SerialPort::closePort()
{
    if(m_fd >= 0)
    {
        tcflush(m_fd, TCIOFLUSH);
        close(m_fd);
        m_fd = -1;
    }
    m_isOpen.store(false);
}

int SerialPort::readData(uint8_t* buf, int maxLen)
{
    if(!m_isOpen.load() || m_fd < 0) return -1;
    return read(m_fd, buf, maxLen);
}

int SerialPort::sendData(const uint8_t* buf, int len)
{
    if(!m_isOpen.load() || m_fd < 0) return -1;
    int ret = write(m_fd, buf, len);
    tcdrain(m_fd);
    if (m_rs485TurnaroundUs > 0)
    {
        usleep(static_cast<useconds_t>(m_rs485TurnaroundUs));
    }
    return ret;
}

bool SerialPort::reconnect()
{
    closePort();
    usleep(500000); // 500ms重连间隔
    return openPort();
}