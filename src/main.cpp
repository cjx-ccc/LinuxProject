#include "GatewayManager.h"
#include "SignalHandler.h"
#include "Daemon.h"
#include "Config.h"
#include "Logger.h"
#include <iostream>
#include <cstring>
#include <thread>
#include <chrono>

void printHelp(const char* programName)
{
    printf("====================================\n");
    printf("  Linux C++ 工业数据采集网关\n");
    printf("====================================\n");
    printf("用法：%s [选项]\n", programName);
    printf("选项：\n");
    printf("  -c <配置文件>  指定配置文件路径（默认：./conf/gateway.ini）\n");
    printf("  -d             以守护进程模式运行\n");
    printf("  -h             显示帮助信息\n");
    printf("====================================\n");
}

int main(int argc, char* argv[])
{
    std::string configPath = "./conf/gateway.ini";
    bool daemonMode = false;

    // 解析命令行参数
    for(int i = 1; i < argc; i++)
    {
        if(strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--help") == 0)
        {
            printHelp(argv[0]);
            return 0;
        }
        else if(strcmp(argv[i], "-c") == 0 && i+1 < argc)
        {
            configPath = argv[++i];
        }
        else if(strcmp(argv[i], "-d") == 0)
        {
            daemonMode = true;
        }
        else
        {
            printf("未知参数：%s\n", argv[i]);
            printHelp(argv[0]);
            return -1;
        }
    }

    // 注册信号处理
    SignalHandler::getInstance().registerSignals();

    // 守护进程模式
    if(daemonMode)
    {
        if(!Daemon::getInstance().createDaemon())
        {
            return -1;
        }
    }

    // 初始化网关
    if(!GatewayManager::getInstance().init(configPath))
    {
        printf("网关初始化失败！\n");
        return -1;
    }

    // 启动网关
    if(!GatewayManager::getInstance().start())
    {
        LOG_FATAL("网关启动失败！");
        return -1;
    }

    // 主线程事件循环
    LOG_INFO("网关主循环启动，输入 Ctrl+C 退出");
    while(!SignalHandler::getInstance().m_quitFlag.load() && GatewayManager::getInstance().isRunning())
    {
        // 处理配置重载
        if(SignalHandler::getInstance().m_reloadFlag.load())
        {
            GatewayManager::getInstance().reloadConfig();
            SignalHandler::getInstance().m_reloadFlag.store(false);
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }

    // 优雅退出
    GatewayManager::getInstance().stop();
    LOG_INFO("程序正常退出");
    return 0;
}