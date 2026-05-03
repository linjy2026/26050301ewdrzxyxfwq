#pragma once

#include "common/Types.hpp"
#include "core/NonCopyable.hpp"
#include <chrono>
#include <cstdint>
#include <memory>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#endif

class Player;

enum class SessionState
{
    New,
    Connected,
    Authenticated,
    Disconnected,
    Reconnecting
};

class Session : private NonCopyable, public std::enable_shared_from_this<Session>
{
public:
    Session(SessionId id, const sockaddr_in& address);
    ~Session() = default;

    SessionId GetId() const { return m_id; }
    const sockaddr_in& GetAddress() const { return m_address; }

    void SetPlayerId(PlayerId id) { m_playerId = id; }
    PlayerId GetPlayerId() const { return m_playerId; }
    
    void SetPlayer(std::shared_ptr<Player> player) { m_player = player; }
    std::shared_ptr<Player> GetPlayer() const { return m_player; }

    SessionState GetState() const { return m_state; }
    void SetState(SessionState state) { m_state = state; }

    void UpdateHeartbeat();
    void UpdateLastActive();
    bool IsTimeout() const;
    bool IsReconnectWindowExpired() const;

    std::chrono::steady_clock::time_point GetLastHeartbeat() const { return m_lastHeartbeat; }
    std::chrono::steady_clock::time_point GetLastActive() const { return m_lastActive; }
    std::chrono::steady_clock::time_point GetDisconnectTime() const { return m_disconnectTime; }

    void SetDisconnectTime(std::chrono::steady_clock::time_point time) { m_disconnectTime = time; }

    bool AddressEquals(const sockaddr_in& other) const;

    uint64_t GetLastClientSequence() const { return m_lastClientSequence; }
    bool ValidateClientSequence(uint64_t seq);
    void UpdateLastClientSequence(uint64_t seq);

    uint64_t GetNextServerSequence();

private:
    SessionId m_id;
    sockaddr_in m_address;
    PlayerId m_playerId = INVALID_PLAYER_ID;
    std::shared_ptr<Player> m_player;
    SessionState m_state = SessionState::New;
    uint64_t m_lastClientSequence = 0;
    uint64_t m_nextServerSequence = 1;

    std::chrono::steady_clock::time_point m_lastHeartbeat;
    std::chrono::steady_clock::time_point m_lastActive;
    std::chrono::steady_clock::time_point m_disconnectTime;
};
