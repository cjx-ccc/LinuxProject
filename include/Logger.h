#pragma once
#include <string>
#include <fstream>
#include <mutex>
#include <atomic>
#include <chrono>
#include <cstdarg>

class Logger {
public:
    enum LogLevel {
        DEBUG = 0,
        INFO,
        WARN,
        ERROR,
        FATAL
    };

    static Logger& getInstance() {
        static Logger instance;
        return instance;
    }

    // 初始化日志
    bool init(const std::string& logDir = "./log",
              const std::string& logName = "gateway",
              LogLevel level = INFO,
              size_t maxFileSize = 10 * 1024 * 1024, // 10MB
              int maxFiles = 10);

    // 日志输出
    void log(LogLevel level, const char* file, int line, const char* format, ...);

    // 设置日志级别
    void setLevel(LogLevel level) { level_ = level; }
    LogLevel getLevel() const { return level_; }

private:
    Logger() : level_(INFO), maxFileSize_(10 * 1024 * 1024), maxFiles_(10), fileSize_(0) {}
    ~Logger();

    // 禁止拷贝
    Logger(const Logger&) = delete;
    Logger& operator=(const Logger&) = delete;

    // 获取当前时间字符串
    std::string getCurrentTime();

    // 获取日志级别字符串
    const char* getLevelString(LogLevel level);

    // 滚动日志
    void rollLog();

    std::string logDir_;
    std::string logName_;
    std::atomic<LogLevel> level_;
    size_t maxFileSize_;
    int maxFiles_;
    size_t fileSize_;

    std::ofstream file_;
    std::mutex mutex_;
};

// 日志宏
#define LOG_DEBUG(format, ...) \
    Logger::getInstance().log(Logger::DEBUG, __FILE__, __LINE__, format, ##__VA_ARGS__)

#define LOG_INFO(format, ...) \
    Logger::getInstance().log(Logger::INFO, __FILE__, __LINE__, format, ##__VA_ARGS__)

#define LOG_WARN(format, ...) \
    Logger::getInstance().log(Logger::WARN, __FILE__, __LINE__, format, ##__VA_ARGS__)

#define LOG_ERROR(format, ...) \
    Logger::getInstance().log(Logger::ERROR, __FILE__, __LINE__, format, ##__VA_ARGS__)

#define LOG_FATAL(format, ...) \
    Logger::getInstance().log(Logger::FATAL, __FILE__, __LINE__, format, ##__VA_ARGS__)