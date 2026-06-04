#pragma once
#include <string>
#include <termios.h>
#include <atomic>

// Linux 串口封装，适用于 RS232/RS485（半双工：发送后需等待总线 turnaround）
class SerialPort
{
public:
    SerialPort(const std::string& devPath, int baudRate = 115200);
    ~SerialPort();

    void setLineConfig(int dataBits, char parity, int stopBits);
    void setRs485TurnaroundUs(int us) { m_rs485TurnaroundUs = us; }

    bool openPort();
    void closePort();
    int readData(uint8_t* buf, int maxLen);  // 升级为uint8_t通用字节流
    int sendData(const uint8_t* buf, int len);
    bool isOpen() const { return m_isOpen.load(); }
    bool reconnect();
    std::string getDevPath() const { return m_devPath; }
    int getBaudRate() const { return m_baudRate; }
    std::string getLastError() const { return m_lastError; }

private:
    bool configPort(int baudRate, int dataBits = 8, char parity = 'N', int stopBits = 1);
    speed_t getBaudRateMacro(int baudRate);

    std::string m_devPath;
    int m_baudRate;
    int m_dataBits = 8;
    char m_parity = 'N';
    int m_stopBits = 1;
    int m_rs485TurnaroundUs = 0;
    int m_fd = -1;
    std::atomic<bool> m_isOpen{false};
    std::string m_lastError;
};