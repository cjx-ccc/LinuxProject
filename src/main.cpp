#include"GatewayManager.h"

void printHelp(const char* programName){
    
}

int main(int argc,char* argv[]){
    std::string configPath="./conf/gateway.ini";
    bool daemonMode=false;

    for(int i=1;i<argc;i++){
        if(strcmp(argv[i],"-h")==0||strcmp(argv[i],"--help")==0){
            printHelp();
            return 0;
        }
        else if(strcmp(argv[i],"-c")==0&&i+1<argc){
            configPath=argv[++i];
        }
        else if(strcmp(argv[i],"-d")==0){
            daemonMode=true;
        }
        else{
            printf();
            printHelp(argv[0]);
            return -1;
        }
    }

    SignalHandler::getInstance().registerSignals();

    if(daemonMode){
        if(!Daemon::getInstance().createDaemon()){
            return -1;
        }
    }

    if(!GatewayManager::getInstance().init(configPath)){
        printf();
        return -1;
    }

    if(!GatewayManager::getInstance().start()){
        LOG_FATAL();
        return -1;
    }

    LOG_INFO();
    while(!SignalHandler::getInstance().m_quitFlag.load()&&GatewwayManager::getInstance().isRunning()){
        if(SignalHandler::getInstance().m_reloadFlag.load()){
            GatewayManager::getInstance().reloadConfig();
            SignalHandler::getInstance().m_reloadFlag.store(false);
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }

    GatewayManager::getInstance().stop();
    LOG_INFO();
    return 0;
}