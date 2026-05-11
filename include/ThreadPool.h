#pragma once


class ThreadPool{
public:
    static ThreadPool& getInstance(){
        static ThreadPool instance;
        return instance;
    }

    void init(int threadNum=std::thread::hardware_concurrency());
    void shutdown();

    template<typename F,typename... Args>
    auto submit(F&& f,Args&&... args)->std::future<decltype(f(args...))>{
        using ReturnType=decltype(f(args...));
        auto task=std::make_shared<std::packaged_task<ReturnType()>>(
            std::bind(std::forward<F>(f),std::forward<Args>(args)...)
        );

        {
            std::lock_guard<std::mutex> lock(m_mutex);
            if(!m_isRunning.load()){
                throw std::runtime_error();
            }
            m_taskQueue.emplace([task](){(*task)();});
        }
       m_cv.notify_one();
        return task->get_future();
    }

    int getThreadNum() const{return m_threads.size();}
    int getPendingTaskNum(){
        std::lock_guard<std::mutex> lock(m_mutex);
        return m_taskQueue.size();
    }

private:
    ThreadPool()=default;
    ~ThreadPool(){shutdown();}
    void workerThread();

    std::vector<std::thread> m_threads;
    std::queue<std::function<void()>> m_taskQueue;
    std::mutex m_mutex;
    std::condition_variable m_cv;
    std::atomic<bool> m_isRunning{false};
}




int func(int x){return x+10;}
auto fn=std::bind(func,5);
std::packaged_task<int()> task(fn);
std::future<int> fu=std::task.get_future();
task();