#pragma once
#include<atomic>
#include<thread>
#include<map>
#include<string>
#include<memory>
#include"SerialPort.h"
#include"TcpServer.h"
#include"TcpClient.h"
#include"IParser.h"
#include"DataBuffer.h"


class GatewayManager{
public:
    static GatewayManager& getInstance(){
        static GatewayManager instance;
        return instance;
    }

    bool init(const std::string& configPath);
    bool start();
    void stop();
    bool isRunning() const {return m_running.load()};
    bool reloadConfig();

private:
    GatewayManager()=default;
    ~GatewayManager(){stop();}

    void serialRecvThreadFunc();
    void tcpRecvThreadFunc();
    void dataProcessThreadFunc();

    void initParsers();

    DataBuffer<std::vector<uint8_t>> m_serialRecvBuffer;
    DataBuffer<std::pair<int,std::vector<uint8_t>>> m_tcpRecvBuffer;
    DataBuffer<std::vector<CollectData>> m_dataProcessBuffer;

    std::shared_ptr<SerialPort> m_serial;
    std::shared_ptr<TcpServer> m_tcpServer;
    std::shared_ptr<TcpClient> m_tcpClient;
    std::map<std::string,std::shared_ptr<IParser>> m_Parsers;

    std::thread m_serialRecvThread;
    std::thread m_tcpRecvThread;
    std::thread m_dataProcessThread;
    std::atomic<bool> m_running{false};

    std::string m_configPath;
    std::string m_serialDev;
    int m_serialBaud;
    std::string m_protocolType;
    bool m_tcpServerEnable;
    int m_tcpServerPort;
    bool m_tcpClientEnable;
    std::string m_tcpServerIp;
    int m_tcpClientPort;
}