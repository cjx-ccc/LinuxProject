#include "SignalHandler.h"
#include <signal.h>

void SignalHandler::signalHandler(int sig)
{
    // 仅设置原子标志，保持 async-signal-safe；日志由主循环处理
    switch (sig)
    {
        case SIGINT:
        case SIGTERM:
            SignalHandler::getInstance().m_quitFlag.store(true);
            break;
        case SIGHUP:
            SignalHandler::getInstance().m_reloadFlag.store(true);
            break;
        default:
            break;
    }
}

void SignalHandler::registerSignals()
{
    struct sigaction sa;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = SA_RESTART;
    sa.sa_handler = signalHandler;

    sigaction(SIGINT, &sa, nullptr);
    sigaction(SIGTERM, &sa, nullptr);
    sigaction(SIGHUP, &sa, nullptr);

    struct sigaction ign;
    sigemptyset(&ign.sa_mask);
    ign.sa_flags = SA_RESTART;
    ign.sa_handler = SIG_IGN;
    sigaction(SIGPIPE, &ign, nullptr);
    sigaction(SIGUSR1, &ign, nullptr);
    sigaction(SIGUSR2, &ign, nullptr);
}
