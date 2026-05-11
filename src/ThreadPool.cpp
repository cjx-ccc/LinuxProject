#include"ThreadPool.h"

void ThreadPool::init(int threadNum){
    if(m_isRunning.load()) return;

    m_isRunning.store(true);
    for(int i=0;i<threadNum;i++){
        m_threads.emplace_back(&ThreadPool::workerThread,this);
    }
    LOG_INFO();
}

void ThreadPool::shutdown(){
    {
        std::lock_guard<mutex> lock(m_mutex);
        if(!m_isRunning.load()) return;
        m_isRunning.store(false);
    }

    m_cv.notify_all();
    for(auto& thread:m_threads){
        if(thread.joinable()) thread.join();
    }
    m_threads.clear();
    LOG_INFO();
}

void ThreadPool::workerThread(){
    LOG_INFO();

    while(m_isRunning.load()){
        std::function<void()> task;
        {
            std::unique_lock<mutex> lock(m_mutex);
            m_cv.wait(lock,{return !m_taskQueue.empty()||!m_isRunning.load();});
            if(m_taskQueue.empty()&&!m_isRunning.load()) break;
            task=std::move(m_taskQueue.front());
            m_taskQueue.pop();
        }

        try{
            task();
        }
        catch(const std::exception& e){
            LOG_ERROR();
        }
        catch(...){
            LOG_ERROR();
        }
    }
    LOG_INFO();
}