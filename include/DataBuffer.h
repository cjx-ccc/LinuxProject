#pragma once
#include<atomic>

template<typename T>
class DataBuffer{
    public:
        DataBuffer(int maxSize=10240):m_maxSize(maxSize),m_stop(false){}

        void push(const T& data){
            std::lock_guard<mutex> lock(m_mutex);
            if(m_queue.size()>=m_maxSize){
                m_queue.pop();
            }
            m_queue.push(data);
            m_cv.notify_one();
        }

        void pushBatch(const std::vector<T>& dataBatch){
            std::lock_guard<mutex> lock(m_mutex);
            for(const auto& data:dataBatch){
                if(m_queue.size()>=m_maxSize){
                    m_queue.pop();
                }
                m_queue.push(data);
            }
            m_cv.notify_one();
        }

        void pop(T& outData,int timeoutMs=100){
            std::unique_lock<mutex> lock(m_mutex);
            if(!m_cv.wait_for(lock,std::chrono::milliseconds(timeoutMs),{
                return !m_queue.empty()||m_stop;
            })){return false;}
            if(m_queue.empty()&&m_stop)return false;
            outData=m_queue.front();
            m_queue.pop();
            return true;
        }

        void popBatch(std::vector<T>& outBatch,int maxBatchSize,int timeoutMs=100){
            std::unique_lock<mutex> lock(m_mutex);
            if(!wait_for(lock,std::chrono::milliseconds(timeoutMs),{
                return m_queue.empty()||m_stop;
            })){return false;}
            if(m_stop&&m_queue.empty()) return false;

            outBatch.clear();
            while(!m_queue.empty()&&outBatch.size()<maxBatchSize){
                outBatch.push_back(m_queue.front());
                m_queue.pop();
            }
            return !outBatch.empty()
        }

        void clear(){
            std::lock_guard<std::mutex> lock(m_mutex);
            while(!m_queue.empty()) m_queue.pop();
        }

        void stop(){
            m_stop=true;
            m_cv.notify_all();
        }

        size_t size(){
            std::lock_guard<std::mutex> lock(m_mutex);
            return m_queue.size();
        }
    private:
        std::mutex m_mutex;
        std::queue<T> m_queue;
        int m_maxSize;
        std::atomic<bool> m_stop;
        std::condition_variable m_cv;
}