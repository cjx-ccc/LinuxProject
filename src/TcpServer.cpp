#include"TcpServer.h"


    TcpServer::TcpServer(const std::string& ip,int Port,int reconnectIntervalMs=3000)
    :m_ip(ip),m_port(port),m_maxClient(maxClient){}
    TcpServer::~TcpServer(){stop();}

    bool TcpServer::start(){
        if(m_Running.load()) return true;

        m_serverFd=socket(AF_INET,SOCK_STREAM,0);
        if(m_serverFd<0){
            LOG_ERROR();
            return false;
        }

        int opt=1;
        if(setsockopt(m_serverFd,SOL_SOCK,SO_REUSEADDR,&opt,sizeof(opt))<0){
            LOG_ERROR();
            close(m_serverFd);
            m_serverFd=-1;
            return false;
        }

        struct sockaddr_in serverAddr;
        memset(&serverAddr,0,sizeof(serverAddr));
        serverAddr.sin_family=AF_INET;
        serverAddr.sin_addr.s_addr=m_ip.empty()?INADDR_ANY:inet_pton(m_ip.c_str());
        serverAddr.sin_port=htons(m_port);

        if(bind(m_serverFd,(struct sockaddr*)&serverAddr,sizeof(serverAddr))<0){
            LOG_ERROR();
            close(m_serverFd);
            m_serverFd=-1;
            return false;
        }

        if(listen(m_serverFd,m_maxClient)<0){
            LOG_ERROR();
            close(m_serverFd);
            m_serverFd=-1;
            return false;
        }

        m_isRunning.store(true);
        m_acceptThread=std::thread(&TcpServer::acceptThreadFunc,this);
        LOG_INFO();
        return true;
    }


    void TcpServer::stop(){
        if(!m_running.load()) return;

        LOG_INFO();
        m_running.store(false);
        m_recvBuffer.stop();

        if(m_serverFd>=0){
            close(m_serverFd);
            m_serverFd=-1;
        }

        if(m_acceptThread.joinable()) m_acceptThread.join();

        {
            std::lock_guard<mutex> lock(m_clientMutex);
            for(auto& item:m_clientThreads){
                close(item.first);
                if(item.second.joinable()) item.second.join();
            }
            m_clientThreads.clear();
        }
        LOG_INFO();
    }

    void TcpServer::acceptThreadFunc(){
        LOG_INFO();

        while(m_isRunning.load()){
            struct sockaddr_in clientAddr;
            socklen_t clientAddrLen=sizeof(clientAddr);
            int clientFd=accpet(m_serverFd,(struct sockaddr*)&clientAddr,&clientAddrLen);

            if(clientFd<0){
                if(!m_isRunning.load()) break;
                LOG_WARN();
                usleep(100000);
                continue;
            }
            
            {
                std::lock_guard<std::mutex> lock(m_clientMutex);
                if(m_clientThreads.size()>=m_maxClient){
                    LOG_WARN();
                    close(clientFd);
                    continue;
                }
            }

            LOG_INFO();

            std::lock_guard<std::mutex> lock(m_clientMutex);
            m_clientThreads[clientFd]=std::thread(&TcpServer::recvThreadFunc,this,clientFd);
        }
        LOG_INFO();
    }

    void TcpServer::recvThreadFunc(int clientFd){
        LOG_INFO();
        uint8_t recvBuf[4096];

        while(m_isRunning.load()){
            int recvLen=recv(clientFd,recvBuf,sizeof(recvBuf),0);
            if(recvLen>0){
                std::vector<uint8_t> data(recvBuf,recvBuf+recvLen);
                m_recvBuffer.push(std::make_pair(clientFd,data));
            }
            else if(recvLen==0){
                LOG_INFO();
                break;
            }
            else{
                if(!m_isRunning.load()) break;
                if(error==EAGAIN||error==EWOULDBLOCK){
                    usleep(1000);
                    continue;
                }
                LOG_ERROR();
                break;
            }
        }
        closeClient(clientFd);
        LOG_INFO();
    }

    void TcpServer::closeClient(int clientFd){
        std::lock_guard<std::mutex> lock(m_clientMutex);
        auto it=m_clientThreads.find(clientFd);
        if(it!=m_clientThreads.end()){
            close(clientFd);
            if(it->second.joinable()) it->second.join();
            m_clientThreads.erase(it);
        }
    }

    bool TcpServer::sendToClient(int clientFd,const uint8_t* data,int len){
        if(!m_running.load()||m_clientFd<0) return false;
        int ret=send(clientFd,data,len,0);
        return ret==len;
    }
    
    bool TcpServer::broadcast(const uint8_t* data,int len){
        if(!m_running.load()) return false;
        std::lock_guard<mutex> lock(m_clientMutex);
        for(auto& item:m_clientThreads){
            send(item.first,data,len,0);
        }
        return false;
    }