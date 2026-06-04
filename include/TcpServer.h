#pragma once
#include <memory>
#include <map>
#include <string>
#include <atomic>
#include <thread>
#include <mutex>
#include <sys/epoll.h>
#include "TcpConnection.h"
#include "DataBuffer.h"

class TcpServer {
public:
    using MessageCallback = TcpConnection::MessageCallback;

    TcpServer(const std::string& ip, int port, int maxEvents = 1024);
    ~TcpServer();

    // 禁止拷贝
    TcpServer(const TcpServer&) = delete;
    TcpServer& operator=(const TcpServer&) = delete;

    // 启动/停止服务器
    bool start();
    void stop();
    bool isRunning() const { return running_; }

    // 设置消息回调
    void setMessageCallback(const MessageCallback& cb) { messageCallback_ = cb; }

    // 发送数据到指定客户端
    bool sendToClient(int clientFd, const char* data, size_t len);
    bool sendToClient(int clientFd, const std::string& data);

    // 广播数据到所有客户端
    bool broadcast(const char* data, size_t len);
    bool broadcast(const std::string& data);

    // 接收数据缓冲区（线程安全）
    DataBuffer<std::pair<int, std::vector<uint8_t>>>& recvBuffer() { return recvBuffer_; }

private:
    // Epoll事件循环
    void eventLoop();

    // 处理新连接
    void handleAccept();

    // 处理连接关闭
    void handleClose(const std::shared_ptr<TcpConnection>& conn);

    // 处理消息
    void handleMessage(const std::shared_ptr<TcpConnection>& conn, Buffer* buf);

    // 添加/修改/删除Epoll事件
    void addEpollEvent(int fd, uint32_t events);
    void modEpollEvent(int fd, uint32_t events);
    void delEpollEvent(int fd);

    std::string ip_;
    int port_;
    int maxEvents_;
    int listenFd_;
    int epollFd_;

    std::atomic<bool> running_;
    std::thread loopThread_;
    std::mutex mutex_;

    // 客户端连接管理：fd -> TcpConnection
    std::map<int, std::shared_ptr<TcpConnection>> connections_;

    MessageCallback messageCallback_;
    DataBuffer<std::pair<int, std::vector<uint8_t>>> recvBuffer_;
};