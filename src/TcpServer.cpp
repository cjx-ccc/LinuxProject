#include "TcpServer.h"
#include "Logger.h"
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <cstring>

TcpServer::TcpServer(const std::string& ip, int port, int maxEvents)
    : ip_(ip),
      port_(port),
      maxEvents_(maxEvents),
      listenFd_(-1),
      epollFd_(-1),
      running_(false) {}

TcpServer::~TcpServer() {
    stop();
}

bool TcpServer::start() {
    if (running_.load(memory_order_acquire)) {
        return true;
    }

    // 创建监听socket
    listenFd_ = socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
    if (listenFd_ == -1) {
        LOG_ERROR("create listen socket failed: %s", strerror(errno));
        return false;
    }

    // 设置地址复用
    int opt = 1;
    if (setsockopt(listenFd_, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) == -1) {
        LOG_ERROR("setsockopt SO_REUSEADDR failed: %s", strerror(errno));
        close(listenFd_);
        return false;
    }

    // 绑定地址
    struct sockaddr_in serverAddr;
    memset(&serverAddr, 0, sizeof(serverAddr));
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_port = htons(port_);
    if (ip_.empty()) {
        serverAddr.sin_addr.s_addr = INADDR_ANY;
    } else {
        if (inet_pton(AF_INET, ip_.c_str(), &serverAddr.sin_addr) <= 0) {
            LOG_ERROR("invalid ip address: %s", ip_.c_str());
            close(listenFd_);
            return false;
        }
    }

    if (bind(listenFd_, (struct sockaddr*)&serverAddr, sizeof(serverAddr)) == -1) {
        LOG_ERROR("bind failed: %s", strerror(errno));
        close(listenFd_);
        return false;
    }

    // 监听
    if (listen(listenFd_, SOMAXCONN) == -1) {
        LOG_ERROR("listen failed: %s", strerror(errno));
        close(listenFd_);
        return false;
    }

    // 创建Epoll实例
    epollFd_ = epoll_create1(EPOLL_CLOEXEC);
    if (epollFd_ == -1) {
        LOG_ERROR("epoll_create1 failed: %s", strerror(errno));
        close(listenFd_);
        return false;
    }

    // 注册监听socket到Epoll（ET边缘触发）
    addEpollEvent(listenFd_, EPOLLIN | EPOLLET);

    running_ = true;
    loopThread_ = std::thread(&TcpServer::eventLoop, this);

    LOG_INFO("TcpServer started on %s:%d", ip_.c_str(), port_);
    return true;
}

void TcpServer::stop() {
    if (!running_) {
        return;
    }

    running_ = false;
    if (loopThread_.joinable()) {
        loopThread_.join();
    }

    // 关闭所有客户端连接
    {
        std::lock_guard<std::mutex> lock(mutex_);
        connections_.clear();
    }

    // 关闭Epoll和监听socket
    if (epollFd_ != -1) {
        close(epollFd_);
        epollFd_ = -1;
    }
    if (listenFd_ != -1) {
        close(listenFd_);
        listenFd_ = -1;
    }

    recvBuffer_.stop();
    LOG_INFO("TcpServer stopped");
}

void TcpServer::eventLoop() {
    struct epoll_event events[maxEvents_];
    while (running_) {
        int nfds = epoll_wait(epollFd_, events, maxEvents_, 100);
        if (nfds == -1) {
            if (errno == EINTR) {
                continue;
            }
            LOG_ERROR("epoll_wait failed: %s", strerror(errno));
            break;
        }

        for (int i = 0; i < nfds; i++) {
            int fd = events[i].data.fd;
            uint32_t revents = events[i].events;

            if (fd == listenFd_) {
                // 新连接
                handleAccept();
            } else {
                // 客户端事件
                std::shared_ptr<TcpConnection> conn;
                {
                    std::lock_guard<std::mutex> lock(mutex_);
                    auto it = connections_.find(fd);
                    if (it == connections_.end()) {
                        continue;
                    }
                    conn = it->second;
                }

                if (revents & (EPOLLIN | EPOLLPRI)) {
                    conn->handleRead();
                }
                if (revents & EPOLLOUT) {
                    conn->handleWrite();
                }
                if (revents & (EPOLLERR | EPOLLHUP | EPOLLRDHUP)) {
                    conn->handleClose();
                }
            }
        }
    }
}

void TcpServer::handleAccept() {
    // ET模式必须循环accept直到EAGAIN
    while (true) {
        struct sockaddr_in clientAddr;
        socklen_t clientAddrLen = sizeof(clientAddr);
        int clientFd = accept4(listenFd_, (struct sockaddr*)&clientAddr, &clientAddrLen,
                               SOCK_NONBLOCK | SOCK_CLOEXEC);
        if (clientFd == -1) {
            if (errno == EAGAIN || errno == EWOULDBLOCK) {
                break; // 没有更多连接
            }
            LOG_ERROR("accept failed: %s", strerror(errno));
            break;
        }

        // 获取客户端地址
        char ipStr[INET_ADDRSTRLEN];
        inet_ntop(AF_INET, &clientAddr.sin_addr, ipStr, sizeof(ipStr));
        std::string peerAddr = std::string(ipStr) + ":" + std::to_string(ntohs(clientAddr.sin_port));

        LOG_INFO("new connection: fd=%d, addr=%s", clientFd, peerAddr);

        // 创建TcpConnection
        auto conn = std::make_shared<TcpConnection>(clientFd, peerAddr);
        conn->setMessageCallback(std::bind(&TcpServer::handleMessage, this, std::placeholders::_1, std::placeholders::_2));
        conn->setCloseCallback(std::bind(&TcpServer::handleClose, this, std::placeholders::_1));
        conn->connectEstablished();

        // 注册到Epoll（ET边缘触发）
        addEpollEvent(clientFd, EPOLLIN | EPOLLET | EPOLLRDHUP);

        // 加入连接管理
        {
            std::lock_guard<std::mutex> lock(mutex_);
            connections_[clientFd] = conn;
        }
    }
}

void TcpServer::handleClose(const std::shared_ptr<TcpConnection>& conn) {
    int fd = conn->fd();
    LOG_INFO("connection closed: fd=%d, addr=%s", fd, conn->peerAddr().c_str());

    // 从Epoll删除
    delEpollEvent(fd);

    // 从连接管理删除
    {
        std::lock_guard<std::mutex> lock(mutex_);
        connections_.erase(fd);
    }

    conn->connectDestroyed();
}

void TcpServer::handleMessage(const std::shared_ptr<TcpConnection>& conn, Buffer* buf) {
    bool consumed = false;
    if (messageCallback_) {
        consumed = messageCallback_(conn, buf);
    }
    const size_t readable = buf->readableBytes();
    if (readable == 0) {
        return;
    }
    if (consumed) {
        // 回调已按需 retrieve，保留未凑齐的半帧
        return;
    }
    std::vector<uint8_t> data(buf->peek(), buf->peek() + readable);
    recvBuffer_.push(std::make_pair(conn->fd(), std::move(data)));
    buf->retrieveAll();
}

bool TcpServer::sendToClient(int clientFd, const char* data, size_t len) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = connections_.find(clientFd);
    if (it == connections_.end() || !it->second->connected()) {
        return false;
    }
    it->second->send(data, len);
    return true;
}

bool TcpServer::sendToClient(int clientFd, const std::string& data) {
    return sendToClient(clientFd, data.data(), data.size());
}

bool TcpServer::broadcast(const char* data, size_t len) {
    std::lock_guard<std::mutex> lock(mutex_);
    for (auto& pair : connections_) {
        if (pair.second->connected()) {
            pair.second->send(data, len);
        }
    }
    return true;
}

bool TcpServer::broadcast(const std::string& data) {
    return broadcast(data.data(), data.size());
}

void TcpServer::addEpollEvent(int fd, uint32_t events) {
    struct epoll_event ev;
    ev.data.fd = fd;
    ev.events = events;
    if (epoll_ctl(epollFd_, EPOLL_CTL_ADD, fd, &ev) == -1) {
        LOG_ERROR("epoll_ctl ADD failed: fd=%d, %s", fd, strerror(errno));
    }
}

void TcpServer::modEpollEvent(int fd, uint32_t events) {
    struct epoll_event ev;
    ev.data.fd = fd;
    ev.events = events;
    if (epoll_ctl(epollFd_, EPOLL_CTL_MOD, fd, &ev) == -1) {
        LOG_ERROR("epoll_ctl MOD failed: fd=%d, %s", fd, strerror(errno));
    }
}

void TcpServer::delEpollEvent(int fd) {
    if (epoll_ctl(epollFd_, EPOLL_CTL_DEL, fd, nullptr) == -1) {
        LOG_ERROR("epoll_ctl DEL failed: fd=%d, %s", fd, strerror(errno));
    }
}