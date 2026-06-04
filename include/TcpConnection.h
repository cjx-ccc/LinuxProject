#pragma once
#include <memory>
#include <functional>
#include <atomic>
#include "Buffer.h"
#include <string>

class TcpConnection : public std::enable_shared_from_this<TcpConnection> {
public:
    // 返回 true 表示回调已消费缓冲区，TcpServer 不再写入默认 recvBuffer
    using MessageCallback = std::function<bool(const std::shared_ptr<TcpConnection>&, Buffer*)>;
    using CloseCallback = std::function<void(const std::shared_ptr<TcpConnection>&)>;

    TcpConnection(int fd, const std::string& peerAddr);
    ~TcpConnection();

    // 禁止拷贝
    TcpConnection(const TcpConnection&) = delete;
    TcpConnection& operator=(const TcpConnection&) = delete;

    // 获取连接信息
    int fd() const { return fd_; }
    const std::string& peerAddr() const { return peerAddr_; }
    bool connected() const { return state_ == kConnected; }

    // 发送数据
    void send(const char* data, size_t len);
    void send(const std::string& data);

    // 关闭连接
    void shutdown();

    // 设置回调
    void setMessageCallback(const MessageCallback& cb) { messageCallback_ = cb; }
    void setCloseCallback(const CloseCallback& cb) { closeCallback_ = cb; }

    // 连接建立/销毁
    void connectEstablished();
    void connectDestroyed();

    // 处理Epoll事件
    void handleRead();
    void handleWrite();
    void handleClose();
    void handleError();

private:
    enum StateE { kDisconnected, kConnecting, kConnected, kDisconnecting };

    void setState(StateE s) { state_ = s; }

    int fd_;
    std::string peerAddr_;
    std::atomic<StateE> state_;

    Buffer inputBuffer_;  // 接收缓冲区
    Buffer outputBuffer_; // 发送缓冲区

    MessageCallback messageCallback_;
    CloseCallback closeCallback_;
};