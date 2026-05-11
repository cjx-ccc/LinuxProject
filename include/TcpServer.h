#pragma once


class TcpServer{
public:
    TcpServer(const std::string& ip,int port,int maxClient=100);
    ~TcpServer();

    bool start();
    void stop();
    bool isRunning() const {return m_isRunning.load();}
    bool sendToClient(int clientFd,const uint8_t*data,int len);
    bool broadcast(const uint8_t*data,int len);

    DataBuffer<std::pair<int,std::vector<uint8_t>>> m_recvBuffer;
private:
    void acceptThreadFunc();
    void recvThreadFunc(int clientFd);
    void closeClient(int clientFd);
    
    std::string m_ip;
    int m_port;
    int m_maxClient;
    int m_serverFd=-1;
    std::atomic<bool> m_isRunning{false};
    std::thread m_acceptThread;
    std::map<int,std::thread> m_clientThreads;
    std::mutex m_clientMutex;
}