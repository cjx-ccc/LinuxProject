#pragma once
#include <atomic>

class SignalHandler
{
public:
    static SignalHandler& getInstance()
    {
        static SignalHandler instance;
        return instance;
    }

    // 注册所有信号处理函数
    void registerSignals();

    // 退出标志
    std::atomic<bool> m_quitFlag{false};
    // 配置重载标志
    std::atomic<bool> m_reloadFlag{false};

private:
    SignalHandler() = default;
    // 信号处理函数
    static void signalHandler(int sig);
};