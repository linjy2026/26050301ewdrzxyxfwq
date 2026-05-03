#pragma once

#include "core/NonCopyable.hpp"
#include "network/Packet.hpp"
#include "network/Session.hpp"
#include <queue>
#include <mutex>
#include <condition_variable>
#include <memory>
#include <atomic>
#include <chrono>

struct NetworkMessage
{
    std::shared_ptr<Session> session;
    Packet packet;
    std::chrono::steady_clock::time_point receivedTime;

    NetworkMessage() = default;
    NetworkMessage(std::shared_ptr<Session> s, Packet&& p)
        : session(std::move(s)), packet(std::move(p))
    {
        receivedTime = std::chrono::steady_clock::now();
    }
};

struct GameMessage
{
    enum class Type
    {
        PlayerMove,
        PlayerStop,
        SkillCast,
        BuffAdd,
        SceneEnter,
        SceneLeave,
        PositionUpdate,
        Broadcast
    };

    Type type;
    PlayerId playerId;
    SceneId sceneId;
    std::vector<uint8_t> data;
    std::chrono::steady_clock::time_point createTime;

    GameMessage() : type(Type::PlayerMove), playerId(INVALID_PLAYER_ID), 
                    sceneId(INVALID_SCENE_ID)
    {
        createTime = std::chrono::steady_clock::now();
    }
};

template<typename T>
class MessageQueue : private NonCopyable
{
public:
    MessageQueue() = default;
    ~MessageQueue() = default;

    void Push(T&& item)
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_queue.push(std::move(item));
        m_condVar.notify_one();
    }

    void Push(const T& item)
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_queue.push(item);
        m_condVar.notify_one();
    }

    bool TryPop(T& item)
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        if (m_queue.empty())
            return false;
        
        item = std::move(m_queue.front());
        m_queue.pop();
        return true;
    }

    bool WaitPop(T& item, std::chrono::milliseconds timeout = std::chrono::milliseconds(100))
    {
        std::unique_lock<std::mutex> lock(m_mutex);
        if (!m_condVar.wait_for(lock, timeout, [this] { return !m_queue.empty(); }))
        {
            return false;
        }
        
        item = std::move(m_queue.front());
        m_queue.pop();
        return true;
    }

    bool Empty() const
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        return m_queue.empty();
    }

    size_t Size() const
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        return m_queue.size();
    }

    void Clear()
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        while (!m_queue.empty())
            m_queue.pop();
    }

private:
    std::queue<T> m_queue;
    mutable std::mutex m_mutex;
    std::condition_variable m_condVar;
};
