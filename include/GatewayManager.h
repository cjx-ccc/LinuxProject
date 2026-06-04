#pragma once
#include <string>
#include <atomic>
#include <memory>
#include <cstdint>
#include <thread>
#include <map>
#include <mutex>
#include <vector>
#include "SerialPort.h"
#include "DataBuffer.h"
#include "IParser.h"
#include "TcpServer.h"
#include "TcpClient.h"
#include "ModbusBridge.h"
#include "ModbusMaster.h"
#include "CanBus.h"

class GatewayManager
{
public:
    static GatewayManager& getInstance()
    {
        static GatewayManager instance;
        return instance;
    }

    bool init(const std::string& configPath);
    bool start();
    void stop();
    bool reloadConfig();
    bool isRunning() const { return m_running.load(); }

private:
    GatewayManager() = default;
    ~GatewayManager() { stop(); }

    void serialRecvThreadFunc();
    void serialParseThreadFunc();
    void networkRecvThreadFunc();
    void dataProcessThreadFunc();
    void modbusPollThreadFunc();
    void canRecvThreadFunc();

    void initParsers();
    std::shared_ptr<IParser> createParser(const std::string& protocolType);
    void enqueueParse(const std::shared_ptr<IParser>& parser, std::mutex& parseMutex,
                      std::vector<uint8_t> rawData);
    void loadRuntimeConfig();

    std::shared_ptr<SerialPort> m_serial;
    std::shared_ptr<TcpServer> m_tcpServer;
    std::shared_ptr<TcpClient> m_tcpClient;
    std::unique_ptr<ModbusBridge> m_modbusBridge;
    ModbusMaster m_modbusMaster;
    std::unique_ptr<CanBus> m_canBus;

    std::map<std::string, std::shared_ptr<IParser>> m_parsers;
    std::shared_ptr<IParser> m_serialParser;
    std::shared_ptr<IParser> m_modbusTcpParser;
    std::shared_ptr<IParser> m_mqttParser;
    std::shared_ptr<IParser> m_canParser;

    std::mutex m_modbusSerialMutex;
    std::mutex m_serialParseMutex;
    std::mutex m_modbusTcpParseMutex;
    std::mutex m_mqttParseMutex;
    std::mutex m_canParseMutex;

    DataBuffer<std::vector<uint8_t>> m_serialRecvBuffer;
    DataBuffer<std::vector<CollectData>> m_dataProcessBuffer;

    std::thread m_serialRecvThread;
    std::thread m_serialParseThread;
    std::thread m_networkRecvThread;
    std::thread m_dataProcessThread;
    std::thread m_modbusPollThread;
    std::thread m_canRecvThread;
    std::atomic<bool> m_running{false};

    std::string m_configPath;
    std::string m_serialDev;
    int m_serialBaud;
    char m_serialParity;
    int m_serialDataBits;
    int m_serialStopBits;
    int m_rs485TurnaroundUs;
    std::string m_protocolType;

    bool m_tcpServerEnable;
    int m_tcpServerPort;
    bool m_tcpClientEnable;
    std::string m_tcpClientIp;
    int m_tcpClientPort;

    bool m_modbusBridgeEnable;
    int m_modbusTimeoutMs;
    bool m_modbusPollEnable;
    uint8_t m_modbusPollSlave;
    uint16_t m_modbusPollStartAddr;
    uint16_t m_modbusPollQuantity;
    int m_modbusPollIntervalMs;

    bool m_canEnable;
    std::string m_canInterface;
    bool m_canFdEnable;
    bool m_canForwardCloud;
};
