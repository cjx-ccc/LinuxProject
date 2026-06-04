#include "TcpClient.h"
#include "Logger.h"
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>
#include <cstring>

#ifndef MSG_NOSIGNAL
#define MSG_NOSIGNAL 0
#endif

TcpClient::TcpClient(const std::string& serverIp, int serverPort, int reconnectIntervalMs)
    : m_serverIp(serverIp), m_serverPort(serverPort), m_reconnectIntervalMs(reconnectIntervalMs) {}

TcpClient::~TcpClient()
{
    stop();
}

bool TcpClient::connectServer()
{
    std::lock_guard<std::mutex> lock(m_connectMutex);
    if(m_isConnected.load()) return true;

    m_clientFd = socket(AF_INET, SOCK_STREAM, 0);
    if(m_clientFd < 0)
    {
        LOG_ERROR("创建客户端socket失败：%s", strerror(errno));
        return false;
    }

    int flags = fcntl(m_clientFd, F_GETFL, 0);
    if(flags < 0 || fcntl(m_clientFd, F_SETFL, flags | O_NONBLOCK) < 0)
    {
        LOG_ERROR("设置非阻塞失败：%s", strerror(errno));
        close(m_clientFd);
        m_clientFd = -1;
        return false;
    }

    struct sockaddr_in serverAddr;
    memset(&serverAddr, 0, sizeof(serverAddr));
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_port = htons(m_serverPort);
    if(inet_pton(AF_INET, m_serverIp.c_str(), &serverAddr.sin_addr) != 1)
    {
        LOG_ERROR("无效的服务器IP：%s", m_serverIp.c_str());
        close(m_clientFd);
        m_clientFd = -1;
        return false;
    }

    int ret = connect(m_clientFd, (struct sockaddr*)&serverAddr, sizeof(serverAddr));
    if(ret == 0)
    {
        m_isConnected.store(true);
        LOG_INFO("成功连接服务器%s:%d", m_serverIp.c_str(), m_serverPort);
        return true;
    }
    if(ret < 0 && errno != EINPROGRESS)
    {
        LOG_ERROR("连接服务器%s:%d失败：%s", m_serverIp.c_str(), m_serverPort, strerror(errno));
        close(m_clientFd);
        m_clientFd = -1;
        return false;
    }

    fd_set wfds;
    FD_ZERO(&wfds);
    FD_SET(m_clientFd, &wfds);
    struct timeval tv = {5, 0};

    ret = select(m_clientFd + 1, NULL, &wfds, NULL, &tv);
    if(ret <= 0)
    {
        LOG_ERROR("连接服务器超时或select失败");
        close(m_clientFd);
        m_clientFd = -1;
        return false;
    }

    int error = 0;
    socklen_t len = sizeof(error);
    if(getsockopt(m_clientFd, SOL_SOCKET, SO_ERROR, &error, &len) != 0)
    {
        LOG_ERROR("getsockopt失败：%s", strerror(errno));
        close(m_clientFd);
        m_clientFd = -1;
        return false;
    }
    if(error != 0)
    {
        LOG_ERROR("连接服务器失败：%s", strerror(error));
        close(m_clientFd);
        m_clientFd = -1;
        return false;
    }

    m_isConnected.store(true);
    LOG_INFO("成功连接服务器%s:%d", m_serverIp.c_str(), m_serverPort);
    return true;
}

void TcpClient::disconnectServer()
{
    std::lock_guard<std::mutex> lock(m_connectMutex);
    if(m_clientFd >= 0)
    {
        close(m_clientFd);
        m_clientFd = -1;
    }
    m_isConnected.store(false);
    m_sendBuffer.clear();
}

bool TcpClient::start()
{
    if(m_isRunning.load()) return true;

    m_isRunning.store(true);
    if(!connectServer())
    {
        LOG_WARN("首次连接服务器失败，启动自动重连");
    }

    m_sendThread = std::thread(&TcpClient::sendThreadFunc, this);
    m_recvThread = std::thread(&TcpClient::recvThreadFunc, this);
    m_reconnectThread = std::thread(&TcpClient::reconnectThreadFunc, this);

    LOG_INFO("TCP客户端启动成功");
    return true;
}

void TcpClient::stop()
{
    if(!m_isRunning.load()) return;

    LOG_INFO("正在停止TCP客户端...");
    m_isRunning.store(false);
    m_sendBuffer.stop();
    m_recvBuffer.stop();

    disconnectServer();

    if(m_sendThread.joinable()) m_sendThread.join();
    if(m_recvThread.joinable()) m_recvThread.join();
    if(m_reconnectThread.joinable()) m_reconnectThread.join();

    LOG_INFO("TCP客户端已停止");
}

void TcpClient::sendThreadFunc()
{
    LOG_INFO("TCP客户端发送线程启动");
    std::vector<uint8_t> data;

    while(m_isRunning.load())
    {
        if(m_sendBuffer.pop(data, 100))
        {
            if(m_isConnected.load() && m_clientFd >= 0)
            {
                int ret = send(m_clientFd, data.data(), data.size(), MSG_NOSIGNAL);
                if(ret < 0)
                {
                    LOG_ERROR("发送数据失败：%s", strerror(errno));
                    disconnectServer();
                }
            }
            data.clear();
        }
    }

    LOG_INFO("TCP客户端发送线程退出");
}

void TcpClient::recvThreadFunc()
{
    LOG_INFO("TCP客户端接收线程启动");
    uint8_t recvBuf[4096];

    while(m_isRunning.load())
    {
        if(!m_isConnected.load())
        {
            usleep(100000);
            continue;
        }

        int recvLen = recv(m_clientFd, recvBuf, sizeof(recvBuf), 0);
        if(recvLen > 0)
        {
            std::vector<uint8_t> data(recvBuf, recvBuf + recvLen);
            m_recvBuffer.push(data);
        }
        else if(recvLen == 0)
        {
            LOG_WARN("服务器断开连接");
            disconnectServer();
        }
        else
        {
            if(errno == EAGAIN || errno == EWOULDBLOCK)
            {
                usleep(1000);
                continue;
            }
            LOG_ERROR("接收数据失败：%s", strerror(errno));
            disconnectServer();
        }
    }

    LOG_INFO("TCP客户端接收线程退出");
}

void TcpClient::reconnectThreadFunc()
{
    LOG_INFO("TCP客户端重连线程启动");

    while(m_isRunning.load())
    {
        if(!m_isConnected.load())
        {
            LOG_INFO("尝试重连服务器...");
            connectServer();
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(m_reconnectIntervalMs));
    }

    LOG_INFO("TCP客户端重连线程退出");
}

bool TcpClient::sendData(const uint8_t* data, int len)
{
    if(!m_isConnected.load()) return false;
    int ret = send(m_clientFd, data, len, 0);
    if(ret < 0)
    {
        disconnectServer();
        return false;
    }
    return ret == len;
}

bool TcpClient::sendDataAsync(const uint8_t* data, int len)
{
    if(!m_isRunning.load()) return false;
    std::vector<uint8_t> sendData(data, data + len);
    m_sendBuffer.push(sendData);
    return true;
}