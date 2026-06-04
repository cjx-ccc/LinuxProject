#pragma once
#include <vector>
#include <string>
#include <cstring>
#include <algorithm>

class Buffer {
public:
    static const size_t kInitialSize = 1024;
    static const size_t kCheapPrepend = 8;

    explicit Buffer(size_t initialSize = kInitialSize)
        : buffer_(kCheapPrepend + initialSize),
          readerIndex_(kCheapPrepend),
          writerIndex_(kCheapPrepend) {}

    // 可读字节数
    size_t readableBytes() const { return writerIndex_ - readerIndex_; }
    // 可写字节数
    size_t writableBytes() const { return buffer_.size() - writerIndex_; }
    // 预留字节数
    size_t prependableBytes() const { return readerIndex_; }

    // 可读数据起始地址
    const char* peek() const { return begin() + readerIndex_; }

    // 读取len字节并移动读指针
    void retrieve(size_t len) {
        if (len < readableBytes()) {
            readerIndex_ += len;
        } else {
            retrieveAll();
        }
    }

    // 读取所有数据
    void retrieveAll() {
        readerIndex_ = kCheapPrepend;
        writerIndex_ = kCheapPrepend;
    }

    // 读取所有数据为string
    std::string retrieveAllAsString() {
        return retrieveAsString(readableBytes());
    }

    // 读取len字节为string
    std::string retrieveAsString(size_t len) {
        std::string result(peek(), len);
        retrieve(len);
        return result;
    }

    // 写入数据
    void append(const char* data, size_t len) {
        ensureWritableBytes(len);
        std::copy(data, data + len, beginWrite());
        writerIndex_ += len;
    }

    void append(const std::string& str) {
        append(str.data(), str.size());
    }

    // 确保有足够可写空间
    void ensureWritableBytes(size_t len) {
        if (writableBytes() < len) {
            makeSpace(len);
        }
    }

    // 可写数据起始地址
    char* beginWrite() { return begin() + writerIndex_; }
    const char* beginWrite() const { return begin() + writerIndex_; }

    // 从fd读取数据到缓冲区（ET模式必须循环读）
    ssize_t readFd(int fd, int* savedErrno);

private:
    char* begin() { return &*buffer_.begin(); }
    const char* begin() const { return &*buffer_.begin(); }

    // 扩容或移动数据腾出空间
    void makeSpace(size_t len) {
        if (writableBytes() + prependableBytes() < len + kCheapPrepend) {
            buffer_.resize(writerIndex_ + len);
        } else {
            // 移动可读数据到缓冲区头部
            size_t readable = readableBytes();
            std::copy(begin() + readerIndex_,
                      begin() + writerIndex_,
                      begin() + kCheapPrepend);
            readerIndex_ = kCheapPrepend;
            writerIndex_ = readerIndex_ + readable;
        }
    }

    std::vector<char> buffer_;
    size_t readerIndex_;
    size_t writerIndex_;
};