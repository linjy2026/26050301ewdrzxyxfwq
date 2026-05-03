#include "network/SessionManager.hpp"
#include "common/Logger.hpp"
#include "game/Player.hpp"
#include <sstream>

Session::Session(SessionId id, const sockaddr_in& address)
    : m_id(id), m_address(address)
{
    auto now = std::chrono::steady_clock::now();
    m_lastHeartbeat = now;
    m_lastActive = now;
}

void Session::UpdateHeartbeat()
{
    m_lastHeartbeat = std::chrono::steady_clock::now();
}

void Session::UpdateLastActive()
{
    m_lastActive = std::chrono::steady_clock::now();
}

bool Session::IsTimeout() const
{
    auto now = std::chrono::steady_clock::now();
    auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
        now - m_lastHeartbeat).count();
    return elapsed > HEARTBEAT_TIMEOUT_MS;
}

bool Session::IsReconnectWindowExpired() const
{
    auto now = std::chrono::steady_clock::now();
    auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
        now - m_disconnectTime).count();
    return elapsed > RECONNECT_WINDOW_MS;
}

bool Session::AddressEquals(const sockaddr_in& other) const
{
    return m_address.sin_addr.s_addr == other.sin_addr.s_addr &&
           m_address.sin_port == other.sin_port;
}

bool Session::ValidateClientSequence(uint64_t seq)
{
    if (seq == 0)
        return true;
    
    if (seq <= m_lastClientSequence)
    {
        LOG_DEBUG("Outdated packet received: seq=", seq, " lastSeq=", m_lastClientSequence);
        return false;
    }
    
    return true;
}

void Session::UpdateLastClientSequence(uint64_t seq)
{
    if (seq > m_lastClientSequence)
    {
        m_lastClientSequence = seq;
    }
}

uint64_t Session::GetNextServerSequence()
{
    return m_nextServerSequence++;
}

SessionManager& SessionManager::Instance()
{
    static SessionManager instance;
    return instance;
}

std::string SessionManager::AddressToString(const sockaddr_in& addr) const
{
    std::ostringstream oss;
    oss << inet_ntoa(addr.sin_addr) << ":" << ntohs(addr.sin_port);
    return oss.str();
}

SessionId SessionManager::GetNextSessionId()
{
    return m_nextSessionId++;
}

std::shared_ptr<Session> SessionManager::CreateSession(const sockaddr_in& address)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    
    SessionId id = GetNextSessionId();
    auto session = std::make_shared<Session>(id, address);
    session->SetState(SessionState::Connected);
    
    m_sessions[id] = session;
    m_addressToSession[AddressToString(address)] = id;
    
    LOG_INFO("New session created: ", id, " from ", AddressToString(address));
    return session;
}

std::shared_ptr<Session> SessionManager::GetSession(SessionId id)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    auto it = m_sessions.find(id);
    return (it != m_sessions.end()) ? it->second : nullptr;
}

std::shared_ptr<Session> SessionManager::GetSessionByAddress(const sockaddr_in& address)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    std::string addrStr = AddressToString(address);
    auto it = m_addressToSession.find(addrStr);
    if (it != m_addressToSession.end())
    {
        auto sessionIt = m_sessions.find(it->second);
        if (sessionIt != m_sessions.end())
            return sessionIt->second;
    }
    return nullptr;
}

std::shared_ptr<Session> SessionManager::GetSessionByPlayerId(PlayerId playerId)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    for (const auto& pair : m_sessions)
    {
        if (pair.second->GetPlayerId() == playerId && 
            pair.second->GetState() == SessionState::Authenticated)
        {
            return pair.second;
        }
    }
    return nullptr;
}

void SessionManager::RemoveSession(SessionId id)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    auto it = m_sessions.find(id);
    if (it != m_sessions.end())
    {
        std::string addrStr = AddressToString(it->second->GetAddress());
        m_addressToSession.erase(addrStr);
        m_sessions.erase(it);
        LOG_INFO("Session removed: ", id);
    }
}

void SessionManager::MarkForReconnect(SessionId id)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    auto it = m_sessions.find(id);
    if (it != m_sessions.end())
    {
        it->second->SetState(SessionState::Reconnecting);
        it->second->SetDisconnectTime(std::chrono::steady_clock::now());
        LOG_INFO("Session marked for reconnect: ", id);
    }
}

void SessionManager::ForEachSession(std::function<void(std::shared_ptr<Session>)> callback)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    for (const auto& pair : m_sessions)
    {
        if (pair.second->GetState() == SessionState::Authenticated)
        {
            callback(pair.second);
        }
    }
}

void SessionManager::CheckTimeouts()
{
    std::vector<SessionId> toRemove;
    
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        for (const auto& pair : m_sessions)
        {
            auto session = pair.second;
            if (session->GetState() == SessionState::Connected ||
                session->GetState() == SessionState::Authenticated)
            {
                if (session->IsTimeout())
                {
                    session->SetState(SessionState::Reconnecting);
                    session->SetDisconnectTime(std::chrono::steady_clock::now());
                    LOG_WARN("Session timeout, marked for reconnect: ", pair.first);
                }
            }
            else if (session->GetState() == SessionState::Reconnecting)
            {
                if (session->IsReconnectWindowExpired())
                {
                    toRemove.push_back(pair.first);
                }
            }
        }
    }
    
    for (SessionId id : toRemove)
    {
        RemoveSession(id);
    }
}

void SessionManager::ClearReconnectingSessions()
{
    std::vector<SessionId> toRemove;
    
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        for (const auto& pair : m_sessions)
        {
            if (pair.second->GetState() == SessionState::Reconnecting)
            {
                toRemove.push_back(pair.first);
            }
        }
    }
    
    for (SessionId id : toRemove)
    {
        RemoveSession(id);
    }
}

size_t SessionManager::GetSessionCount() const
{
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_sessions.size();
}

void SessionManager::BroadcastToScene(SceneId sceneId, const std::vector<uint8_t>& data, 
                                       PlayerId excludePlayerId)
{
    // 这个函数需要UDPNetwork来发送数据，在GameEngine中实现广播逻辑
}
