#pragma once
#include <string>
#include <atomic>

class Daemon
{
public:
    static Daemon& getInstance()
    {
        static Daemon instance;
        return instance;
    }

    // 创建守护进程，返回true=子进程（守护进程），false=父进程（直接退出）
    bool createDaemon();
    // 检查是否为守护进程模式
    bool isDaemonMode() const { return m_isDaemon.load(); }

private:
    Daemon() = default;
    std::atomic<bool> m_isDaemon{false};
};