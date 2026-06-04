#include "ThreadPool.h"
#include "Logger.h"

void ThreadPool::init(int threadNum)
{
    if(m_isRunning.load()) return;

    if(threadNum <= 0)
    {
        threadNum = 1;
    }

    m_isRunning.store(true);
    for(int i = 0; i < threadNum; i++)
    {
        m_threads.emplace_back(&ThreadPool::workerThread, this);
    }
    LOG_INFO("线程池初始化完成，工作线程数：%d", threadNum);
}

void ThreadPool::shutdown()
{
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        if(!m_isRunning.load()) return;
        m_isRunning.store(false);
    }

    m_cv.notify_all();
    for(auto& thread : m_threads)
    {
        if(thread.joinable()) thread.join();
    }
    m_threads.clear();
    LOG_INFO("线程池已安全关闭");
}

void ThreadPool::workerThread()
{
    LOG_INFO("工作线程启动，线程ID：%lu", std::this_thread::get_id());

    while(m_isRunning.load())
    {
        std::function<void()> task;
        {
            std::unique_lock<std::mutex> lock(m_mutex);
            m_cv.wait(lock, [this]() {
                return !m_taskQueue.empty() || !m_isRunning.load();
            });

            if(!m_isRunning.load() && m_taskQueue.empty()) break;

            task = std::move(m_taskQueue.front());
            m_taskQueue.pop();
        }

        // 执行任务，捕获异常避免线程崩溃
        try
        {
            task();
        }
        catch(const std::exception& e)
        {
            LOG_ERROR("线程池任务执行异常：%s", e.what());
        }
        catch(...)
        {
            LOG_ERROR("线程池任务执行未知异常");
        }
    }

    LOG_INFO("工作线程退出，线程ID：%lu", std::this_thread::get_id());
}