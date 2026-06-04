#include "Logger.h"
#include <sys/stat.h>
#include <cstdio>
#include <cstring>
#include <cerrno>
#include <algorithm>

Logger::~Logger() {
    if (file_.is_open()) {
        file_.close();
    }
}

bool Logger::init(const std::string& logDir, const std::string& logName,
                  LogLevel level, size_t maxFileSize, int maxFiles) {
    std::lock_guard<std::mutex> lock(mutex_);

    logDir_ = logDir;
    logName_ = logName;
    level_ = level;
    maxFileSize_ = maxFileSize;
    maxFiles_ = maxFiles;

    // 创建日志目录
    if (mkdir(logDir_.c_str(), 0755) == -1 && errno != EEXIST) {
        fprintf(stderr, "create log directory failed: %s\n", strerror(errno));
        return false;
    }

    // 打开日志文件
    std::string logPath = logDir_ + "/" + logName_ + ".log";
    file_.open(logPath, std::ios::app | std::ios::binary);
    if (!file_.is_open()) {
        fprintf(stderr, "open log file failed: %s\n", logPath.c_str());
        return false;
    }

    // 获取当前文件大小
    file_.seekp(0, std::ios::end);
    fileSize_ = file_.tellp();

    return true;
}

void Logger::log(LogLevel level, const char* file, int line, const char* format, ...) {
    if (level < level_) {
        return;
    }

    std::lock_guard<std::mutex> lock(mutex_);

    // 格式化日志内容
    char buf[1024];
    va_list args;
    va_start(args, format);
    vsnprintf(buf, sizeof(buf), format, args);
    va_end(args);

    // 构造日志行
    std::string logLine = "[" + getCurrentTime() + "] "
                        + "[" + getLevelString(level) + "] "
                        + "[" + file + ":" + std::to_string(line) + "] "
                        + buf + "\n";

    // 输出到控制台
    printf("%s", logLine.c_str());

    // 输出到文件
    if (file_.is_open()) {
        file_ << logLine;
        file_.flush();
        fileSize_ += logLine.size();

        // 检查是否需要滚动日志
        if (fileSize_ >= maxFileSize_) {
            rollLog();
        }
    }
}

std::string Logger::getCurrentTime() {
    auto now = std::chrono::system_clock::now();
    std::time_t nowTime = std::chrono::system_clock::to_time_t(now);
    struct tm tmTime;
    localtime_r(&nowTime, &tmTime);

    char buf[64];
    strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", &tmTime);
    return std::string(buf);
}

const char* Logger::getLevelString(LogLevel level) {
    switch (level) {
        case DEBUG: return "DEBUG";
        case INFO:  return "INFO";
        case WARN:  return "WARN";
        case ERROR: return "ERROR";
        case FATAL: return "FATAL";
        default:    return "UNKNOWN";
    }
}

void Logger::rollLog() {
    file_.close();

    // 重命名旧日志文件
    for (int i = maxFiles_ - 1; i > 0; i--) {
        std::string oldName = logDir_ + "/" + logName_ + ".log." + std::to_string(i);
        std::string newName = logDir_ + "/" + logName_ + ".log." + std::to_string(i + 1);
        rename(oldName.c_str(), newName.c_str());
    }

    std::string currentLog = logDir_ + "/" + logName_ + ".log";
    std::string firstLog = logDir_ + "/" + logName_ + ".log.1";
    rename(currentLog.c_str(), firstLog.c_str());

    // 打开新日志文件
    file_.open(currentLog, std::ios::app | std::ios::binary);
    fileSize_ = 0;
}