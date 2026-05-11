#include"GatewayManager.h"
#include"Config.h"

bool GatewayManager::init(const std::string& configPath){
    m_configPath = configPath;
    
    if(!Config::getInstance().loadConfig(configPath))
    {
        LOG_FATAL("加载配置文件失败：%s", configPath.c_str());
        return false;
    }
    LOG_INFO("配置文件加载成功：%s", configPath.c_str());

    m_serialDev = Config::getInstance().getString("serial", "dev_path", "/dev/ttyUSB0");
    m_serialBaud = Config::getInstance().getInt("serial", "baud_rate", 115200);
    m_protocolType = Config::getInstance().getString("protocol", "type", "DHT11");
    m_tcpServerEnable = Config::getInstance().getBool("tcp_server", "enable", false);
    m_tcpServerPort = Config::getInstance().getInt("tcp_server", "port", 8888);
    m_tcpClientEnable = Config::getInstance().getBool("tcp_client", "enable", false);
    m_tcpServerIp = Config::getInstance().getString("tcp_client", "server_ip", "127.0.0.1");
    m_tcpClientPort = Config::getInstance().getInt("tcp_client", "server_port", 9999);

    // 初始化日志系统
    std::string logDir = Config::getInstance().getString("log", "dir", "./log");
    std::string logName = Config::getInstance().getString("log", "name", "gateway");
    int logLevel = Config::getInstance().getInt("log", "level", 1);
    int maxFileSize = Config::getInstance().getInt("log", "max_file_size_mb", 100);
    int maxBackup = Config::getInstance().getInt("log", "max_backup_count", 10);
    if(!Logger::getInstance().init(logDir,logName,logLevel,maxFileSize,maxBackup)){
        LOG_FATAL();
        return fasle;
    }

    int threadNum=Config::getInstance().getInt("thread_pool", "thread_num",std::thread::hardware_concurrency());
    ThreadPool::getInstance().init(threadNum);

    std::string dbPath=Config::getInstance().getString("database","db_path","./data/gateway.db");
    if(!SqliteHandler::getInstance().init(dbPath)){
        LOG_FATAL();
        return false;
    }

    initParsers();

    m_serial=std::make_shared<SerialPort>(m_serialDev,m_serialBaud);

    if(m_tcpServerEnable){
        m_tcpServer=std::make_shared<TcpServer>("",m_tcpServerPort);
    }

    if(m_tcpClientEnable){
        m_tcpClient=std::make_shared<TcpClient>(m_tcpServerIp,m_tcpClientPort);
    }

    LOG_INFO();
    return true;
}

void GatewayManager::initParsers(){
    m_parsers["DHT11"]=std::make_shared<DHT11Parser>();
    m_parsers["ModbusRTU"]=std::make_shared<ModbusParser>();
    m_parsers["ModbusTCP"]=std::make_shared<ModbusParser>();
    m_parsers["MQTT"]=std::make_shared<MqttParser>();

    LOG_INFO();
}

bool GatewayManager::start(){
    if(m_running.load()) return true;

    if(!m_serial->openPort()){
        LOG_ERROR();
        return false;
    }
    LOG_INFO();

    if(m_tcpServerEnable&&m_tcpServer){
        if(!m_tcpServer->start()){
            LOG_ERROR();
            return false;
        }
    }

    if(m_tcpClientEnable&&m_tcpClient){
        if(!m_tcpClient->start()){
            LOG_ERROR();
            return false;
        }
    }

    m_running.store(true);

    m_serialRecvThread=std::thread(&GatewayManager::serialRecvThreadFunc,this);
    m_tcpRecvThread=std::thread(&GatewayManager::tcpRecvThreadFunc,this);
    m_dataProcessThread=std::thread(&GatewayManager::dataProcessThreadFunc,this);

    LOG_INFO();
    return true;
}

void GatewayManager::stop(){
    if(!m_running.load()) return;

    LOG_INFO();
    m_running.store(false);

    m_serialRecvBuffer.stop();
    m_tcpRecvBuffer.stop();
    m_processedDataBuffer.stop();

    if(m_serialRecvThread.joinable()) m_serialRecvThread.join();
    if(m_tcpRecvThread.joinable()) m_tcpRecvThread.join();
    if(m_dataProcessThread.joinable()) m_dataProcessThread.join();

    if(m_tcpServer) m_tcpServer->stop();
    if(m_tcpClient) m_tcpClient->stop();

    m_serial->closePort();

    SqliteHandler::getInstance().close();

    ThreadPool::getInstance().shutdown();

    LOG_INFO();
}

bool GatewayManager::reloadConfig(){
    LOG_INFO();

    stop();

    bool ret=init(m_configPath);
    if(ret){
        ret=start();
    }
    if(ret){
        LOG_INFO();
    }
    else{
        LOG_ERROR();
    }
    return ret;
}

void GatewayManager::serialRecvThreadFunc(){
    LOG_INFO();
    uint8_t recvBuf[4096];

    while(m_running.load()){
        if(!m_serial->isOpen()){
            LOG_WARN();
            if(m_serial->reconnect()){
                LOG_INFO();
            }
            else{
                std::this_thread::sleep_for(std::chrono::seconds(1));
                continue;
            }
        }

    int recvLen=m_serial->readData(recvBuf,sizeof(recvBuf)-1);
    if(recvLen>0){
        std::vector<uint8_t> data(recvBuf,recvBuf+recvLen);
        m_serialRecvBuffer.push(data);
    }
    else if(recvLen<0){
        LOG_WARN();
        m_serial->closePort();
    }

    usleep(1000);
    }
    LOG_INFO();
}

void GatewayManager::tcpRecvThreadFunc(){
    LOG_INFO();
    std::pair<int,std::vector<uint8_t>> data;

    while(m_running.load()){
        if(!m_tcpServerEnable||!m_tcpServer){
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            continue;
        }

        if(m_tcpServer->m_recvBuffer.pop(data,100)){
            m_tcpRecvBuffer.push(data);
            data.second.clear();
        }
    }
    LOG_INFO();
}

void GatewayManager::dataProcessThreadFunc(){
    LOG_INFO();
    std::vector<uint8_t> serialData;
    std::pair<int,std::vector<uint8_t>> tcpData;
    std::vector<CollectData> parsedData;

    auto parserIt=m_parsers.find(m_protocolType);
    if(parserIt==m_parsers.end()){
        LOG_ERROR();
        return;
    }
    auto parser=parserIt->second;

    while(m_running.load()){
        if(m_serialRecvBuffer.pop(serialData,50)){
            ThreadPool::getInstance().submit({
                std::vector<CollectData> result;
                parser->parse(serialData,result);
                if(!result.empty()){
                    m_processedDataBuffer.push(result);
                }
            });
            serialData.clear();
        }

        if(m_tcpRecvBuffer.pop(tcpData,50)){
            ThreadPool::getInstance().submit({
                std::vector<CollectData> result;
                parser->parse(tcpData.second,result);
                if(!result.empty()){
                    m_processedDataBuffer.push(result);
                }
            });
            tcpData.second.clear();
        }

        std::vector<CollectData> dataList;
        if(m_processDataBuffer.pop(dataList,50)){
            SqlistHandler::getInstance().insertBatchData(dataList);

            if(m_tcpClientEnable&&m_tcpClient&&m_tcpClient->isConnected()){
                for(const auto& data:dataList){
                    char sendBuf[512];
                    snprintf(sendBuf,sizeof(sendBuf),
                 "{\"timestamp\":%lu,\"device\":\"%s\"
                 ,\"sensor\":\"%s\",\"value\":%.2f,\"unit\":\"%s\"}\n",
                data.timestamp,data.deviceAddr.c_str(),data.sensorType.c_str(),
            data.value,data.unit.c_str());
            m_tcpClient->sendDataAsync((uint8_t*)sendBuf,strlen(sendBuf));
                }
            }

            if(tcpServerEnable&&m_tcpServer){
                for(const auto& data:dataList){
                    char sendBuf[512];
                    snprintf(sendBuf,sizeof(sendBuf),
                "[%lu]%s %s:%.2f %s\n",data.timestamp, data.deviceAddr.c_str(), data.sensorType.c_str(),
                        data.value, data.unit.c_str());
                    m_tcpServer->broadcast((unit8_t*)sendBuf,strlen(sendBuf));
                }
            }

            for(const auto&data : dataList){
                LOG_INFO();
            }
            dataList.clear();
        }
    }
    LOG_INFO();
}