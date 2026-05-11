#pragma once


class TcpClient{
public:
    TcpClient(const std::string& serverIp,int serverPort,int reconnectIntervalMs=3000);
    ~TcpClient();

    bool start();
    void stop();
    bool isConnect() const {return m_isConnected.load();}
    bool sendData(const uint8_t* data,int len);
    bool sendDataAsync(const uint8_t data,int len);

    DataBuffer<std::vector<uint8_t>> m_recvBuffer;
private:
    bool connectServer();
    void disconnectServer();
    void sendThreadFunc();
    void recvThreadFunc();
    void reconnectThreadFunc();

    std::string m_serverIp;
    int m_serverPort;
    int m_reconnectIntervalMs;
    int m_clientFd=-1;
    std::atomic<bool> m_isRunning{false};
    std::atomic<bool> m_isConnected{fasle};

    std::thread m_sendThread;
    std::thread m_recvThread;
    std::thread m_reconnectThread;

    DataBuffer<std::vector<uint8_t>> m_sendBuffer;
    std::mutex m_connectMutex;
}