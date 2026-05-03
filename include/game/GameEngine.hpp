#pragma once

#include "common/Types.hpp"
#include "core/MessageQueue.hpp"
#include "network/Packet.hpp"
#include "core/NonCopyable.hpp"
#include "game/Skill.hpp"
#include <memory>
#include <atomic>
#include <thread>
#include <chrono>
#include <vector>
#include <unordered_set>
#include <map>

class Buff;
class Player;
class Session;

struct DamageEvent
{
    PlayerId targetId;
    PlayerId casterId;
    float damage;
    bool isCritical;
    SkillId skillId;
    uint64_t eventTick;
};

struct BuffOperation
{
    enum class Type { Add, Remove, Update };
    
    Type type;
    PlayerId targetId;
    BuffId buffId;
    std::shared_ptr<Buff> buff;
    uint64_t operationTick;
};

class GameEngine : private NonCopyable
{
public:
    static GameEngine& Instance();

    bool Initialize();
    void Shutdown();

    void Start();
    void Stop();

    void HandleNetworkMessage(std::shared_ptr<Session> session, Packet& packet);
    void EnqueueNetworkMessage(std::shared_ptr<Session> session, Packet&& packet);

    uint64_t GetCurrentTick() const { return m_currentTick; }
    float GetDeltaTime() const { return m_deltaTime; }
    uint64_t GetTickRate() const { return m_tickRate; }

    void SetTickRate(uint64_t rate) { m_tickRate = rate; }

    void BroadcastToScene(SceneId sceneId, const Packet& packet, 
                          PlayerId excludePlayerId = INVALID_PLAYER_ID);
    void SendToPlayer(PlayerId playerId, const Packet& packet);
    void FlushMessageQueue();

    void OnPlayerLogin(std::shared_ptr<Session> session, PlayerId playerId, const std::string& playerName);
    void OnPlayerLogout(PlayerId playerId);

    void OnPlayerMoveStart(PlayerId playerId, const Vector2& direction);
    void OnPlayerMoveStop(PlayerId playerId);
    void OnPlayerPositionUpdate(PlayerId playerId, const Vector2& position);

    void OnSkillCast(PlayerId playerId, SkillId skillId, const Vector2& targetPos, PlayerId targetId);
    void OnBuffApply(PlayerId targetId, BuffId buffId, PlayerId casterId);

    void CleanupDisconnectedPlayers();

private:
    GameEngine() = default;
    ~GameEngine() { Shutdown(); }

    void GameLoop();
    void ProcessNetworkMessages();
    void UpdatePlayerMovementAndSync(float deltaTime);
    void ProcessPendingDamageEvents();
    void ProcessPendingBuffOperations();

    void HandleLogin(std::shared_ptr<Session> session, Packet& packet);
    void HandleMoveStart(std::shared_ptr<Session> session, Packet& packet);
    void HandleMoveStop(std::shared_ptr<Session> session, Packet& packet);
    void HandlePositionUpdate(std::shared_ptr<Session> session, Packet& packet);
    void HandleSkillCast(std::shared_ptr<Session> session, Packet& packet);
    void HandleDisconnect(std::shared_ptr<Session> session, Packet& packet);

    void NotifyPlayerEnter(std::shared_ptr<Player> player, const std::vector<PlayerId>& neighbors);
    void NotifyPlayerEnter(std::shared_ptr<Player> player, const std::vector<PlayerId>& neighbors,
                            const Vector2& currentPosition);
    void NotifyPlayerLeave(std::shared_ptr<Player> player, const std::vector<PlayerId>& neighbors);
    void NotifyPlayerLeave(std::shared_ptr<Player> player, const std::vector<PlayerId>& neighbors,
                            const Vector2& lastPosition);
    void SyncPositionToViewers(std::shared_ptr<Player> player, 
                                const std::unordered_set<PlayerId>& viewers,
                                const Vector2& position);
    void SyncPositionToNeighbors(std::shared_ptr<Player> player);
    void SyncPlayersInView(std::shared_ptr<Player> player);

    void QueueDamageEvent(const DamageEvent& event);
    void QueueBuffOperation(const BuffOperation& op);

    std::atomic<bool> m_running{false};
    std::unique_ptr<std::thread> m_gameThread;

    MessageQueue<NetworkMessage> m_networkQueue;
    
    std::vector<DamageEvent> m_pendingDamageEvents;
    std::vector<BuffOperation> m_pendingBuffOperations;
    
    struct QueuedPacket
    {
        PlayerId targetPlayerId;
        uint64_t sequence;
        Packet packet;
    };
    std::vector<QueuedPacket> m_messageQueue;
    uint64_t m_nextSendSequence = 1;

    uint64_t m_tickRate = 60;
    uint64_t m_currentTick = 0;
    float m_deltaTime = 1.0f / 60.0f;
    std::chrono::steady_clock::time_point m_lastTickTime;
};
