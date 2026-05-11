#pragma once
#include<atomic>

class Daemon{
public:
    static Daemon& getInstance(){
        static Daemon instance;
        return instance;
    }

    bool createDaemon();

    bool isDaemonMode() const {return m_isDaemon.load();}

private:
    Daemon()=default;
    std::atomic<bool> m_isDaemon{false};
}