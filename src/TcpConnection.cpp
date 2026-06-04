#include "TcpConnection.h"
#include "Logger.h"
#include <unistd.h>
#include <sys/socket.h>
#include <errno.h>
#include <cstring>

TcpConnection::TcpConnection(int fd, const std::string& peerAddr)
    : fd_(fd),
      peerAddr_(peerAddr),
      state_(kConnecting) {
    LOG_INFO("TcpConnection created: fd=%d, addr=%s", fd, peerAddr.c_str());
}

TcpConnection::~TcpConnection() {
    LOG_INFO("TcpConnection destroyed: fd=%d, addr=%s", fd_, peerAddr_.c_str());
    close(fd_);
}

void TcpConnection::connectEstablished() {
    setState(kConnected);
}

void TcpConnection::connectDestroyed() {
    setState(kDisconnected);
}

void TcpConnection::handleRead() {
    // ET 模式：单次事件内尽量读空内核缓冲，避免漏读
    while (true) {
        int savedErrno = 0;
        ssize_t n = inputBuffer_.readFd(fd_, &savedErrno);

        if (n > 0) {
            continue;
        }
        if (n == 0) {
            handleClose();
            return;
        }
        if (savedErrno == EAGAIN || savedErrno == EWOULDBLOCK) {
            break;
        }
        LOG_ERROR("TcpConnection read error: %s", strerror(savedErrno));
        handleError();
        return;
    }

    if (inputBuffer_.readableBytes() > 0 && messageCallback_) {
        messageCallback_(shared_from_this(), &inputBuffer_);
    } else if (inputBuffer_.readableBytes() > 0) {
        inputBuffer_.retrieveAll();
    }
}

void TcpConnection::handleWrite() {
    if (state_ != kConnected) {
        return;
    }

    ssize_t n = write(fd_, outputBuffer_.peek(), outputBuffer_.readableBytes());
    if (n > 0) {
        outputBuffer_.retrieve(n);
        if (outputBuffer_.readableBytes() == 0) {
            // 发送完成，可关闭写端
            if (state_ == kDisconnecting) {
                shutdown();
            }
        }
    } else {
        if (errno != EAGAIN && errno != EWOULDBLOCK) {
            LOG_ERROR("TcpConnection write error: %s", strerror(errno));
            handleError();
        }
    }
}

void TcpConnection::handleClose() {
    setState(kDisconnected);
    closeCallback_(shared_from_this());
}

void TcpConnection::handleError() {
    int err = 0;
    socklen_t len = sizeof(err);
    getsockopt(fd_, SOL_SOCKET, SO_ERROR, &err, &len);
    LOG_ERROR("TcpConnection error: %s", strerror(err));
    handleClose();
}

void TcpConnection::send(const char* data, size_t len) {
    if (state_ != kConnected) {
        return;
    }

    ssize_t nwrote = 0;
    size_t remaining = len;
    bool faultError = false;

    // 如果发送缓冲区为空，直接发送
    if (outputBuffer_.readableBytes() == 0) {
        nwrote = write(fd_, data, len);
        if (nwrote >= 0) {
            remaining -= nwrote;
            if (remaining == 0) {
                return;
            }
        } else {
            if (errno != EAGAIN && errno != EWOULDBLOCK) {
                LOG_ERROR("TcpConnection send error: %s", strerror(errno));
                faultError = true;
            }
        }
    }

    if (!faultError && remaining > 0) {
        // 剩余数据加入发送缓冲区
        outputBuffer_.append(data + nwrote, remaining);
    }
}

void TcpConnection::send(const std::string& data) {
    send(data.data(), data.size());
}

void TcpConnection::shutdown() {
    if (state_ == kConnected) {
        setState(kDisconnecting);
        if (outputBuffer_.readableBytes() == 0) {
            ::shutdown(fd_, SHUT_WR);
        }
    }
}