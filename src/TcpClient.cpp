#include"TcpClient.h"


#include<mutex>



TcpClient::TcpClient(const std::string& serverIp,int serverPort,int reconnectIntervalMs)
:m_serverIp(serverIp),m_serverPort(serverPort),m_reconnectInterMs(reconnectInterMs){}

TcpClient::~TcpClient(){
    stop();
}

bool TcpClient::connectServer(){
    std::lock_guard<mutex> lock(m_connectMutex);
    if(m_isConnected.load()) return true;

    m_clientFd=sock(AF_INET,SOCK_STREAM,0);
    if(m_clientFd<0){
        LOG_ERROR();
        return false;
    }

    int flags=fcntl(m_clientFd,F_GETFL,0);
    fcntl(m_clientFd,F_SETFL,flags|O_NONBLOCK);

    struct sockaddr_in serverAddr;
    memset(&serverAddr,0,sizeof(serverAddr));
    serverAddr.sin_family=AF_INET;
    serverAddr.sin_addr.s_addr=inet_pton(m_serverIp.c_str());
    serverAddr.sin_port=htons(m_serverPort);

    int ret=connect(m_clientFd,(struct sockaddr*)&serverAddr,sizeof(serverAddr));
    if(ret<0&&srrno!=EINPROGRESS){
        LOG_ERROR();
        close(m_clientFd);
        m_clientFd=-1;
        return false;
    }

    fd_set wfds;
    struct timeval tv={1,0};
    FD_ZERO(&wfds);
    FD_SET(m_clientFd,&wfds);

    ret=select(m_clientFd+1,NULL,&wfds,NULL,&tv);
    if(ret<0){
        LOG_ERROR();
        close(m_clientFd);
        m_clientFd=-1;
        return false;
    }

    int error=0;
    socklen_t len=sizeof(error);
    getsockopt(m_clientFd,SOL_SOCKET,SO_ERROR,&error,&len);
    if(error!=0){
        LOG_ERROR();
        close(m_clientFd);
        m_clientFd=-1;
        return false;
    }

    m_isConnected.store(true);
    LOG_INFO();
    return true;
}

void TcpClient::disConnectServer(){
    std::lock_guard<std::mutex> lock(m_connectMutex);
    if(m_clientFd>=0){
        close(m_clientFd);
        m_clientFd=-1;
    }
    m_isConnected.store(false);
    m_sendBuffer.clear();
}

bool TcpClient::start(){
    if(m_isRunning.load()) return true;

    
    if(!connectServer()){
        LOG_ERROR();
    }
    m_isRunning.store(true);

    m_sendThread=std::thread(TcpClient::sendThreadFunc,this);
    m_recvThread=std::thread(TcpClient::recvThreadFunc,this);
    m_reconnectThread=std::thread(TcpClient::reconnectThreadFunc,this);

    LOG_INFO();
    return true;
}

void TcpClient::stop(){
    if(!m_isRunning.load()) return;

    LOG_INFO();
    m_isRunning.store(false);
    m_sendBuffer.stop();
    m_recvBuffer.stop();

    disconnectServer();

    if(m_sendThread.joinable()) m_sendThread.join();
    if(m_recvThread.joinable()) m_recvThread.join();
    if(m_reconnectThread.joinable()) m_reconnectThread.join();

    LOG_INFO();
}

void TcpClient::sendThreadFunc(){
    LOG_INFO();
    std::vector<uint8_t> data;

    while(m_isRunning.load()){
        if(m_sendBuffer.pop(data,100)){
            if(m_isConnected.load()){
                int ret=send(m_clientFd,data.data(),data.size(),0);
                if(ret<0){
                    LOG_ERROR();
                    disconnectServer();
                }
            }
            data.clear();
        }
    }
    LOG_INFO();
}

void TcpClient::recvThreadFunc(){
    LOG_INFO();
    uint8_t recvBuf[4096];

    while(m_isRunning.load()){
        if(m_isConnected.load()){
            usleep(100000);
            continue;
        }

        int recvLen=recv(m_clientFd,recvBuf,sizeof(recvBuf),0);
        if(recvLen>0){
            std::vector<uint8_t> data(recvBuf,recvBuf+recvLen);
            m_recvBuffer.push(data);
        }
        else if(recvLen==0){
            LOG_WARN();
            disconnectServer();
        }
        else{
            if(errno==EAGAIN||errno==EWOULDBLOCK){
                usleep(1000);
                continue;
            }
            LOG_ERROR();
            disconnectServer();
        }
    }
    LOG_INFO();
}

void TcpClient::reconnectThreadFunc(){
    LOG_INFO();

    while(m_isRunning.load()){
        if(!m_isConnected.load()){
            LOG_INFO();
            connectServer();
        }
        std::this_thread::sleep_for(std::chrono::millisecond(m_reconnectIntervalMs));
    }
    LOG_INFO();
}

bool TcpClient::sendData(const uint8_t* data,int len){
    if(!m_isConnected.load()) return false;
    int ret=send(m_clientFd,data,len,0);
    if(ret<0){
        disconnectServer();
        return false;
    }
    return ret==len;
}

bool TcpClient::sendDataAsync(const uint8_t* data,int len){
    if(!m_isRunning.load()) return false;
    std::vector<uint8_t> sendData(data,data+len);
    m_sendBuffer.push(sendData);
    return true;
}