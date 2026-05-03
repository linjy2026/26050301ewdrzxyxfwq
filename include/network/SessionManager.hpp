#pragma once

#include "network/Session.hpp"
#include "common/Types.hpp"
#include "core/NonCopyable.hpp"
#include <unordered_map>
#include <memory>
#include <mutex>
#include <vector>
#include <functional>

class SessionManager : private NonCopyable
{
public:
    static SessionManager& Instance();

    std::shared_ptr<Session> CreateSession(const sockaddr_in& address);
    std::shared_ptr<Session> GetSession(SessionId id);
    std::shared_ptr<Session> GetSessionByAddress(const sockaddr_in& address);
    std::shared_ptr<Session> GetSessionByPlayerId(PlayerId playerId);

    void RemoveSession(SessionId id);
    void MarkForReconnect(SessionId id);
    
    void ForEachSession(std::function<void(std::shared_ptr<Session>)> callback);
    
    void CheckTimeouts();
    void ClearReconnectingSessions();

    size_t GetSessionCount() const;
    SessionId GetNextSessionId();

    void BroadcastToScene(SceneId sceneId, const std::vector<uint8_t>& data, 
                           PlayerId excludePlayerId = INVALID_PLAYER_ID);

private:
    SessionManager() = default;
    ~SessionManager() = default;

    SessionId m_nextSessionId = 1;
    mutable std::mutex m_mutex;
    
    std::unordered_map<SessionId, std::shared_ptr<Session>> m_sessions;
    std::unordered_map<std::string, SessionId> m_addressToSession;
    
    std::string AddressToString(const sockaddr_in& addr) const;
};
