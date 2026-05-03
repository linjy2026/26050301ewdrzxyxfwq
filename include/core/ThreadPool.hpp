#pragma once

#include "core/NonCopyable.hpp"
#include <vector>
#include <thread>
#include <functional>
#include <queue>
#include <mutex>
#include <condition_variable>
#include <atomic>
#include <future>
#include <memory>
#include <type_traits>

class TaskQueue : private NonCopyable
{
public:
    using Task = std::function<void()>;

    TaskQueue() = default;
    ~TaskQueue() = default;

    void Push(Task&& task)
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_tasks.push(std::move(task));
        m_condVar.notify_one();
    }

    bool TryPop(Task& task)
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        if (m_tasks.empty())
            return false;
        
        task = std::move(m_tasks.front());
        m_tasks.pop();
        return true;
    }

    bool WaitPop(Task& task)
    {
        std::unique_lock<std::mutex> lock(m_mutex);
        m_condVar.wait(lock, [this] { return !m_tasks.empty() || m_stopped; });
        
        if (m_stopped && m_tasks.empty())
            return false;
        
        task = std::move(m_tasks.front());
        m_tasks.pop();
        return true;
    }

    bool Empty() const
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        return m_tasks.empty();
    }

    size_t Size() const
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        return m_tasks.size();
    }

    void Stop()
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_stopped = true;
        m_condVar.notify_all();
    }

    bool IsStopped() const { return m_stopped; }

private:
    std::queue<Task> m_tasks;
    mutable std::mutex m_mutex;
    std::condition_variable m_condVar;
    std::atomic<bool> m_stopped{false};
};

class ThreadPool : private NonCopyable
{
public:
    static ThreadPool& Instance();

    void Start(size_t numThreads = std::thread::hardware_concurrency());
    void Stop();

    template<typename F, typename... Args>
    auto Submit(F&& f, Args&&... args) 
        -> std::future<typename std::result_of<F(Args...)>::type>
    {
        using return_type = typename std::result_of<F(Args...)>::type;
        
        auto task = std::make_shared<std::packaged_task<return_type()>>(
            std::bind(std::forward<F>(f), std::forward<Args>(args)...)
        );
        
        std::future<return_type> result = task->get_future();
        m_taskQueue.Push([task]() { (*task)(); });
        
        return result;
    }

    size_t GetThreadCount() const { return m_workers.size(); }
    bool IsRunning() const { return m_running; }

private:
    ThreadPool() = default;
    ~ThreadPool() { Stop(); }

    void WorkerLoop();

    TaskQueue m_taskQueue;
    std::vector<std::thread> m_workers;
    std::atomic<bool> m_running{false};
};
