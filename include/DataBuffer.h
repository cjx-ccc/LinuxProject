#pragma once
#include <queue>
#include <mutex>
#include <condition_variable>
#include <atomic>
#include <vector>
#include <chrono>

// 线程安全有界缓冲区：满则丢最旧；stop 后 pop 可唤醒退出
template<typename T>
class DataBuffer
{
public:
    explicit DataBuffer(int maxSize = 10240) : m_maxSize(maxSize), m_stop(false) {}

    void push(const T& data)
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        if(m_stop.load()) return;
        if(static_cast<int>(m_queue.size()) >= m_maxSize)
        {
            m_queue.pop();
        }
        m_queue.push(data);
        m_cv.notify_one();
    }

    void pushBatch(const std::vector<T>& dataBatch)
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        if(m_stop.load()) return;
        for(const auto& data : dataBatch)
        {
            if(static_cast<int>(m_queue.size()) >= m_maxSize) m_queue.pop();
            m_queue.push(data);
        }
        m_cv.notify_one();
    }

    bool pop(T& outData, int timeoutMs = 100)
    {
        std::unique_lock<std::mutex> lock(m_mutex);
        if(!m_cv.wait_for(lock, std::chrono::milliseconds(timeoutMs), [this]() {
            return !m_queue.empty() || m_stop.load();
        }))
        {
            return false;
        }
        if(m_stop.load() && m_queue.empty()) return false;

        outData = std::move(m_queue.front());
        m_queue.pop();
        return true;
    }

    bool popBatch(std::vector<T>& outBatch, int maxBatchSize, int timeoutMs = 100)
    {
        std::unique_lock<std::mutex> lock(m_mutex);
        if(!m_cv.wait_for(lock, std::chrono::milliseconds(timeoutMs), [this]() {
            return !m_queue.empty() || m_stop.load();
        }))
        {
            return false;
        }
        if(m_stop.load() && m_queue.empty()) return false;

        outBatch.clear();
        while(!m_queue.empty() && static_cast<int>(outBatch.size()) < maxBatchSize)
        {
            outBatch.push_back(std::move(m_queue.front()));
            m_queue.pop();
        }
        return !outBatch.empty();
    }

    void clear()
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        while(!m_queue.empty()) m_queue.pop();
    }

    void stop()
    {
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            m_stop.store(true);
        }
        m_cv.notify_all();
    }

    size_t size()
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        return m_queue.size();
    }

private:
    std::queue<T> m_queue;
    std::mutex m_mutex;
    std::condition_variable m_cv;
    int m_maxSize;
    std::atomic<bool> m_stop;
};
