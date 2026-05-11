#include"SignalHandler.h"

void SingalHandler::signalHandler(int sig){
    switch(sig){
        case SIGINT:
        case SIGTERM:
            LOG_INFO();
            SignalHandler::getInstance().m_quitFlag.store(true);
            break;
        case SIGHUP:
            LOG_INFO();
            SingalHandler::getInstance().m_reloadFlag.store(true);
            break;
        case SIGPIPE:
            LOG_WARN();
            break;
        default:
            LOG_WARN();
            break;
    }
}

void SingalHandler::registerSingnals(){
    signal(SIGINT,signalHandler);
    signal(SIGPIPE,signalHandler);
    signal(SIGTERM,signalHandler);
    signal(SIGHUP,signalHandler);

    signal(SIGUSR1,SIG_IGN);
    signal(SIGUSR2,SIG_IGN);

    LOG_INFO();
}