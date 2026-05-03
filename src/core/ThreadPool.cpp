#include "core/ThreadPool.hpp"
#include "common/Logger.hpp"
#include <iostream>

ThreadPool& ThreadPool::Instance()
{
    static ThreadPool instance;
    return instance;
}

void ThreadPool::Start(size_t numThreads)
{
    if (m_running)
    {
        LOG_WARN("ThreadPool already running");
        return;
    }

    if (numThreads == 0)
    {
        numThreads = std::thread::hardware_concurrency();
        if (numThreads == 0)
            numThreads = 4;
    }

    m_running = true;
    
    for (size_t i = 0; i < numThreads; ++i)
    {
        m_workers.emplace_back(&ThreadPool::WorkerLoop, this);
    }

    LOG_INFO("ThreadPool started with ", numThreads, " threads");
}

void ThreadPool::Stop()
{
    if (!m_running)
        return;

    m_taskQueue.Stop();
    
    for (auto& worker : m_workers)
    {
        if (worker.joinable())
            worker.join();
    }
    
    m_workers.clear();
    m_running = false;
    
    LOG_INFO("ThreadPool stopped");
}

void ThreadPool::WorkerLoop()
{
    while (m_running)
    {
        TaskQueue::Task task;
        if (m_taskQueue.WaitPop(task))
        {
            try
            {
                task();
            }
            catch (const std::exception& e)
            {
                LOG_ERROR("Exception in worker thread: ", e.what());
            }
            catch (...)
            {
                LOG_ERROR("Unknown exception in worker thread");
            }
        }
    }
}
