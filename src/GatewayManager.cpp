#include "GatewayManager.h"
#include "Config.h"
#include "SqliteHandler.h"
#include "ThreadPool.h"
#include "Logger.h"
#include "ModbusParser.h"
#include "DHT11Parser.h"
#include "MqttParser.h"
#include "CanParser.h"
#include <chrono>
#include <iostream>
#include <system_error>
#include <sstream>
#include <iomanip>

namespace {

std::string cfgStr(const std::string& sec1, const std::string& key1,
                   const std::string& sec2, const std::string& key2,
                   const std::string& def)
{
    auto& c = Config::getInstance();
    std::string v = c.getString(sec1, key1, "");
    if (!v.empty())
    {
        return v;
    }
    v = c.getString(sec2, key2, "");
    return v.empty() ? def : v;
}

int cfgInt(const std::string& sec1, const std::string& key1,
           const std::string& sec2, const std::string& key2, int def)
{
    auto& c = Config::getInstance();
    const std::string v1 = c.getString(sec1, key1, "");
    if (!v1.empty())
    {
        return c.getInt(sec1, key1, def);
    }
    const std::string v2 = c.getString(sec2, key2, "");
    if (!v2.empty())
    {
        return c.getInt(sec2, key2, def);
    }
    return def;
}

bool cfgBool(const std::string& sec1, const std::string& key1,
             const std::string& sec2, const std::string& key2, bool def)
{
    auto& c = Config::getInstance();
    const std::string v1 = c.getString(sec1, key1, "");
    if (!v1.empty())
    {
        return c.getBool(sec1, key1, def);
    }
    const std::string v2 = c.getString(sec2, key2, "");
    if (!v2.empty())
    {
        return c.getBool(sec2, key2, def);
    }
    return def;
}

} // namespace

std::shared_ptr<IParser> GatewayManager::createParser(const std::string& protocolType)
{
    if (protocolType == "ModbusRTU")
    {
        return std::make_shared<ModbusParser>(false);
    }
    if (protocolType == "ModbusTCP")
    {
        return std::make_shared<ModbusParser>(true);
    }
    if (protocolType == "DHT11")
    {
        return std::make_shared<DHT11Parser>();
    }
    if (protocolType == "MQTT")
    {
        return std::make_shared<MqttParser>();
    }
    if (protocolType == "CAN")
    {
        return std::make_shared<CanParser>();
    }
    return nullptr;
}

void GatewayManager::loadRuntimeConfig()
{
    m_serialDev = cfgStr("serial", "dev_path", "Serial", "dev", "/dev/ttyUSB0");
    m_serialBaud = cfgInt("serial", "baud_rate", "Serial", "baud", 115200);
    m_protocolType = cfgStr("protocol", "type", "Protocol", "type", "ModbusRTU");

    std::string parity = cfgStr("serial", "parity", "Serial", "parity", "N");
    m_serialParity = parity.empty() ? 'N' : parity[0];
    m_serialDataBits = cfgInt("serial", "data_bits", "Serial", "data_bits", 8);
    m_serialStopBits = cfgInt("serial", "stop_bits", "Serial", "stop_bits", 1);
    m_rs485TurnaroundUs = cfgInt("serial", "rs485_turnaround_us", "Serial", "rs485_turnaround_us", 2000);

    m_tcpServerEnable = cfgBool("tcp_server", "enable", "TcpServer", "enable", false);
    m_tcpServerPort = cfgInt("tcp_server", "port", "TcpServer", "port", 8888);
    m_tcpClientEnable = cfgBool("tcp_client", "enable", "TcpClient", "enable", false);
    m_tcpClientIp = cfgStr("tcp_client", "server_ip", "TcpClient", "ip", "127.0.0.1");
    m_tcpClientPort = cfgInt("tcp_client", "server_port", "TcpClient", "port", 9999);

    m_modbusBridgeEnable = cfgBool("modbus", "tcp_rtu_bridge_enable", "Modbus", "bridge_enable", false);
    m_modbusTimeoutMs = cfgInt("modbus", "response_timeout_ms", "Modbus", "timeout_ms", 500);
    m_modbusPollEnable = cfgBool("modbus", "poll_enable", "Modbus", "poll_enable", false);
    m_modbusPollSlave = static_cast<uint8_t>(cfgInt("modbus", "poll_slave_id", "Modbus", "poll_slave", 1));
    m_modbusPollStartAddr = static_cast<uint16_t>(cfgInt("modbus", "poll_start_addr", "Modbus", "poll_addr", 0));
    m_modbusPollQuantity = static_cast<uint16_t>(cfgInt("modbus", "poll_quantity", "Modbus", "poll_qty", 4));
    m_modbusPollIntervalMs = cfgInt("modbus", "poll_interval_ms", "Modbus", "poll_interval_ms", 1000);

    m_canEnable = cfgBool("can", "enable", "CAN", "enable", false);
    m_canInterface = cfgStr("can", "interface", "CAN", "interface", "can0");
    m_canFdEnable = cfgBool("can", "canfd_enable", "CAN", "canfd", false);
    m_canForwardCloud = cfgBool("can", "forward_to_tcp", "CAN", "forward_tcp", true);
}

void GatewayManager::initParsers()
{
    const char* keys[] = {"ModbusRTU", "ModbusTCP", "DHT11", "MQTT", "CAN"};
    for (const char* key : keys)
    {
        m_parsers[key] = createParser(key);
    }

    m_serialParser = createParser(m_protocolType);
    if (!m_serialParser)
    {
        LOG_WARN("未知串口协议 %s，回退 ModbusRTU", m_protocolType.c_str());
        m_protocolType = "ModbusRTU";
        m_serialParser = m_parsers["ModbusRTU"];
    }

    m_modbusTcpParser = m_parsers["ModbusTCP"];
    m_mqttParser = m_parsers["MQTT"];
    m_canParser = m_parsers["CAN"];
}

void GatewayManager::enqueueParse(const std::shared_ptr<IParser>& parser, std::mutex& parseMutex,
                                  std::vector<uint8_t> rawData)
{
    if (!m_running.load() || !parser || rawData.empty())
    {
        return;
    }

    try
    {
        ThreadPool::getInstance().submit([parser, &parseMutex, raw = std::move(rawData), this]() mutable {
            std::lock_guard<std::mutex> lock(parseMutex);
            std::vector<CollectData> parseResult;
            parser->parse(raw, parseResult);
            if (!parseResult.empty())
            {
                m_dataProcessBuffer.pushBatch(parseResult);
            }
        });
    }
    catch (const std::exception& e)
    {
        LOG_WARN("提交解析任务失败: %s", e.what());
    }
}

bool GatewayManager::init(const std::string& configPath)
{
    m_configPath = configPath;

    if (!Logger::getInstance().init())
    {
        fprintf(stderr, "日志系统初始化失败\n");
        return false;
    }

    if (!Config::getInstance().loadConfig(configPath))
    {
        LOG_ERROR("加载配置文件失败: %s", configPath.c_str());
        return false;
    }

    loadRuntimeConfig();
    initParsers();

    m_modbusBridge = std::make_unique<ModbusBridge>();
    m_modbusBridge->configure(m_modbusTimeoutMs, m_rs485TurnaroundUs);
    m_modbusMaster.setResponseTimeoutMs(m_modbusTimeoutMs);
    m_modbusMaster.setPostSendDelayUs(m_rs485TurnaroundUs);

    int poolThreads = Config::getInstance().getInt("thread_pool", "thread_num", 0);
    if (poolThreads <= 0)
    {
        poolThreads = static_cast<int>(std::thread::hardware_concurrency());
        if (poolThreads <= 0)
        {
            poolThreads = 4;
        }
    }
    ThreadPool::getInstance().init(poolThreads);
    LOG_INFO("线程池初始化 工作线程=%d", poolThreads);

    const std::string dbPath = cfgStr("database", "db_path", "Database", "path", "./data/gateway.db");
    if (!SqliteHandler::getInstance().init(dbPath))
    {
        LOG_ERROR("数据库初始化失败: %s", dbPath.c_str());
        return false;
    }

    if (m_canEnable)
    {
        m_canBus = std::make_unique<CanBus>();
    }

    LOG_INFO("网关初始化完成 Modbus桥接=%d CAN=%d", m_modbusBridgeEnable ? 1 : 0, m_canEnable ? 1 : 0);
    return true;
}

bool GatewayManager::start()
{
    if (m_running.load())
    {
        return true;
    }

    if (ThreadPool::getInstance().getThreadNum() == 0)
    {
        int poolThreads = Config::getInstance().getInt("thread_pool", "thread_num", 0);
        if (poolThreads <= 0)
        {
            poolThreads = static_cast<int>(std::thread::hardware_concurrency());
            if (poolThreads <= 0)
            {
                poolThreads = 4;
            }
        }
        ThreadPool::getInstance().init(poolThreads);
    }

    m_serial = std::make_shared<SerialPort>(m_serialDev, m_serialBaud);
    m_serial->setLineConfig(m_serialDataBits, m_serialParity, m_serialStopBits);
    m_serial->setRs485TurnaroundUs(m_rs485TurnaroundUs);
    if (!m_serial->openPort())
    {
        LOG_ERROR("串口打开失败 %s: %s", m_serialDev.c_str(), m_serial->getLastError().c_str());
        m_serial.reset();
        return false;
    }
    LOG_INFO("串口就绪 %s %d%c%d (RS485 turnaround=%dus)",
             m_serialDev.c_str(), m_serialBaud, m_serialParity, m_serialStopBits, m_rs485TurnaroundUs);

    if (m_tcpServerEnable)
    {
        m_tcpServer = std::make_shared<TcpServer>("", m_tcpServerPort);
        if (!m_tcpServer->start())
        {
            LOG_ERROR("TcpServer 启动失败 port=%d", m_tcpServerPort);
            m_serial->closePort();
            m_serial.reset();
            m_tcpServer.reset();
            return false;
        }
        if (m_modbusBridgeEnable && m_modbusBridge)
        {
            m_modbusBridge->attach(m_tcpServer, m_serial, &m_modbusSerialMutex);
        }
        LOG_INFO("TcpServer 监听 %d", m_tcpServerPort);
    }

    if (m_tcpClientEnable)
    {
        m_tcpClient = std::make_shared<TcpClient>(m_tcpClientIp, m_tcpClientPort);
        if (!m_tcpClient->start())
        {
            LOG_ERROR("TcpClient 连接失败 %s:%d", m_tcpClientIp.c_str(), m_tcpClientPort);
            if (m_tcpServer)
            {
                m_tcpServer->stop();
                m_tcpServer.reset();
            }
            m_serial->closePort();
            m_serial.reset();
            m_tcpClient.reset();
            return false;
        }
    }

    if (m_canEnable && m_canBus)
    {
        if (!m_canBus->open(m_canInterface, m_canFdEnable))
        {
            LOG_WARN("CAN 打开失败 %s，继续运行其它模块", m_canInterface.c_str());
            m_canBus.reset();
            m_canEnable = false;
        }
        else
        {
            LOG_INFO("CAN 已打开 %s", m_canInterface.c_str());
        }
    }

    m_running.store(true);

    try
    {
        m_serialRecvThread  = std::thread(&GatewayManager::serialRecvThreadFunc, this);
        m_serialParseThread = std::thread(&GatewayManager::serialParseThreadFunc, this);
        m_networkRecvThread = std::thread(&GatewayManager::networkRecvThreadFunc, this);
        m_dataProcessThread = std::thread(&GatewayManager::dataProcessThreadFunc, this);
        if (m_modbusPollEnable)
        {
            m_modbusPollThread = std::thread(&GatewayManager::modbusPollThreadFunc, this);
        }
        if (m_canEnable && m_canBus)
        {
            m_canRecvThread = std::thread(&GatewayManager::canRecvThreadFunc, this);
        }
    }
    catch (const std::system_error& e)
    {
        LOG_ERROR("创建线程失败: %s", e.what());
        stop();
        return false;
    }

    LOG_INFO("网关启动完成");
    return true;
}

void GatewayManager::stop()
{
    if (!m_running.load())
    {
        return;
    }

    m_running.store(false);

    if (m_serial)
    {
        m_serial->closePort();
    }
    if (m_tcpServer)
    {
        m_tcpServer->stop();
    }
    if (m_tcpClient)
    {
        m_tcpClient->stop();
    }
    if (m_canBus)
    {
        m_canBus->close();
    }

    m_serialRecvBuffer.stop();
    if (m_tcpServer)
    {
        m_tcpServer->recvBuffer().stop();
    }
    if (m_tcpClient)
    {
        m_tcpClient->recvBuffer().stop();
    }
    m_dataProcessBuffer.stop();

    if (m_serialRecvThread.joinable()) m_serialRecvThread.join();
    if (m_serialParseThread.joinable()) m_serialParseThread.join();
    if (m_networkRecvThread.joinable()) m_networkRecvThread.join();
    if (m_dataProcessThread.joinable()) m_dataProcessThread.join();
    if (m_modbusPollThread.joinable()) m_modbusPollThread.join();
    if (m_canRecvThread.joinable()) m_canRecvThread.join();

    ThreadPool::getInstance().shutdown();
    SqliteHandler::getInstance().close();

    m_serial.reset();
    m_tcpServer.reset();
    m_tcpClient.reset();
    m_canBus.reset();

    LOG_INFO("网关已停止");
}

bool GatewayManager::reloadConfig()
{
    if (!Config::getInstance().reloadConfig())
    {
        return false;
    }
    loadRuntimeConfig();
    LOG_INFO("配置已重载（串口/CAN/Modbus 参数下次启动生效）");
    return true;
}

void GatewayManager::serialRecvThreadFunc()
{
    uint8_t buf[1024];
    while (m_running.load())
    {
        if (!m_serial || !m_serial->isOpen())
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            if (m_serial && m_serial->reconnect())
            {
                LOG_INFO("串口重连成功");
            }
            continue;
        }

        const int n = m_serial->readData(buf, sizeof(buf));
        if (n > 0)
        {
            m_serialRecvBuffer.push(std::vector<uint8_t>(buf, buf + n));
        }
        else
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
    }
}

void GatewayManager::serialParseThreadFunc()
{
    std::vector<uint8_t> rawData;
    while (m_running.load())
    {
        if (m_serialRecvBuffer.pop(rawData, 100))
        {
            enqueueParse(m_serialParser, m_serialParseMutex, std::move(rawData));
        }
    }
}

void GatewayManager::networkRecvThreadFunc()
{
    std::vector<uint8_t> rawData;
    std::pair<int, std::vector<uint8_t>> tcpRaw;

    while (m_running.load())
    {
        bool didWork = false;

        if (m_tcpServerEnable && m_tcpServer && m_tcpServer->isRunning() && !m_modbusBridgeEnable)
        {
            if (m_tcpServer->recvBuffer().pop(tcpRaw, 50))
            {
                enqueueParse(m_modbusTcpParser, m_modbusTcpParseMutex, std::move(tcpRaw.second));
                didWork = true;
            }
        }

        if (m_tcpClientEnable && m_tcpClient && m_tcpClient->isConnected())
        {
            if (m_tcpClient->recvBuffer().pop(rawData, 50))
            {
                enqueueParse(m_mqttParser, m_mqttParseMutex, std::move(rawData));
                didWork = true;
            }
        }

        if (!didWork)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
    }
}

void GatewayManager::modbusPollThreadFunc()
{
    LOG_INFO("Modbus 主站轮询线程启动 slave=%u addr=%u qty=%u interval=%dms",
             m_modbusPollSlave, m_modbusPollStartAddr, m_modbusPollQuantity, m_modbusPollIntervalMs);

    while (m_running.load())
    {
        if (!m_serial || !m_serial->isOpen())
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
            continue;
        }

        const auto req = ModbusMaster::buildReadHoldingRegisters(
            m_modbusPollSlave, m_modbusPollStartAddr, m_modbusPollQuantity);
        std::vector<uint8_t> resp;
        if (m_modbusMaster.transactRtu(*m_serial, m_modbusSerialMutex, req, resp))
        {
            enqueueParse(m_parsers["ModbusRTU"], m_serialParseMutex, resp);
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(m_modbusPollIntervalMs));
    }
}

void GatewayManager::canRecvThreadFunc()
{
    LOG_INFO("CAN 接收线程启动");
    while (m_running.load())
    {
        if (!m_canBus || !m_canBus->isOpen())
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            continue;
        }

        CanFrameMsg frame;
        if (!m_canBus->recvFrame(frame, 100))
        {
            continue;
        }

        enqueueParse(m_canParser, m_canParseMutex, CanParser::packFrame(frame));

        if (m_canForwardCloud && m_tcpClient && m_tcpClient->isConnected())
        {
            std::ostringstream oss;
            oss << "CAN ";
            oss << (frame.extended ? "EXT" : "STD") << " ID=0x"
                << std::hex << std::uppercase << frame.canId << std::dec << " DLC=" << static_cast<int>(frame.dlc)
                << " DATA=";
            for (int i = 0; i < frame.dlc; ++i)
            {
                oss << std::hex << std::setw(2) << std::setfill('0') << static_cast<int>(frame.data[i]) << ' ';
            }
            oss << "\n";
            const std::string line = oss.str();
            m_tcpClient->sendDataAsync(reinterpret_cast<const uint8_t*>(line.data()),
                                       static_cast<int>(line.size()));
        }
    }
}

void GatewayManager::dataProcessThreadFunc()
{
    std::vector<CollectData> batchData;
    while (m_running.load())
    {
        if (!m_dataProcessBuffer.popBatch(batchData, 100, 1000))
        {
            continue;
        }

        try
        {
            ThreadPool::getInstance().submit([batch = std::move(batchData)]() {
                const size_t n = batch.size();
                if (SqliteHandler::getInstance().insertBatchData(batch))
                {
                    LOG_INFO("批量入库成功 条数:%zu", n);
                }
                else
                {
                    LOG_ERROR("批量入库失败 条数:%zu", n);
                }
            });
        }
        catch (const std::exception& e)
        {
            LOG_WARN("提交入库任务失败: %s", e.what());
        }
    }
}
