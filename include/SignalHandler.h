#pragma once

class SingalHandler{
public:
    static SingalHandler& getInstance(){
        static SingalHandler instance;
        return instance;
    }

    void registerSignals();

    std::atomic<bool> m_quitFlag{false};
    std::atomic<bool> m_reloadFlag{false};

private::
    SingalHandler()=default;

    static void signalHandler(int sig);
}