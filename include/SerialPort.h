#pragma once


class SerialPort{
public:
    SerialPort(const std::string& devPath,int baudRate=115200);
    ~SerialPort();

    bool openPort();
    void closePort();
    int readData(uint8_t* buf,int maxLen);
    int sendData(const uint8_t* buf,int len);
    bool isOpen() const {return m_isOpen.load();}
    bool reconnect();
    std::string getDevPath() const {return m_devPath;}
    int getBaudRate() const {return m_baudRate;}
    std::string getLastError() const {return m_lastError;}
private:
    bool configPort(int baudRate,int dataBits=8,char parity='N',int stopBits=1);
    speed_t getBaudRateMacro(int baudRate);

    std::atomic<bool> m_isOpen{fasle};
    std::string m_devPath;
    int m_baudRate;
    int m_fd=-1;
    std::string m_lastError;
}