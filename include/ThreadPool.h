#pragma once
#include <vector>
#include <queue>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <atomic>
#include <future>
#include <functional>
#include <stdexcept>

class ThreadPool
{
public:
    static ThreadPool& getInstance()
    {
        static ThreadPool instance;
        return instance;
    }

    void init(int threadNum = std::thread::hardware_concurrency());
    void shutdown();

    // 提交任务接口，支持任意函数和参数，返回future获取结果
    template<typename F, typename... Args>
    auto submit(F&& f, Args&&... args) -> std::future<decltype(f(args...))>
    {
        using ReturnType = decltype(f(args...));
        auto task = std::make_shared<std::packaged_task<ReturnType()>>(
            std::bind(std::forward<F>(f), std::forward<Args>(args)...)
        );

        {
            std::lock_guard<std::mutex> lock(m_mutex);
            if(!m_isRunning.load())
            {
                throw std::runtime_error("线程池已停止，无法提交任务");
            }
            m_taskQueue.emplace([task]() { (*task)(); });
        }

        m_cv.notify_one();
        return task->get_future();
    }

    int getThreadNum() const { return m_threads.size(); }
    int getPendingTaskNum()
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        return m_taskQueue.size();
    }

private:
    ThreadPool() = default;
    ~ThreadPool() { shutdown(); }
    void workerThread();

    std::vector<std::thread> m_threads;
    std::queue<std::function<void()>> m_taskQueue;
    std::mutex m_mutex;
    std::condition_variable m_cv;
    std::atomic<bool> m_isRunning{false};
};