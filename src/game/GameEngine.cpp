#include "game/GameEngine.hpp"
#include "game/Scene.hpp"
#include "game/AOI.hpp"
#include "game/Player.hpp"
#include "game/Skill.hpp"
#include "game/Buff.hpp"
#include "network/SessionManager.hpp"
#include "network/UDPNetwork.hpp"
#include "storage/FileStorage.hpp"
#include "common/Logger.hpp"
#include <algorithm>

GameEngine& GameEngine::Instance()
{
    static GameEngine instance;
    return instance;
}

bool GameEngine::Initialize()
{
    LOG_INFO("GameEngine initializing...");

    auto& sceneManager = SceneManager::Instance();
    sceneManager.CreateScene(1, "MainTown", SceneBounds(0, 2000, 0, 2000));
    sceneManager.CreateScene(2, "BattleField", SceneBounds(0, 1000, 0, 1000));

    m_lastTickTime = std::chrono::steady_clock::now();
    
    LOG_INFO("GameEngine initialized");
    return true;
}

void GameEngine::Shutdown()
{
    Stop();
    LOG_INFO("GameEngine shutdown");
}

void GameEngine::Start()
{
    if (m_running)
        return;

    m_running = true;
    m_gameThread = std::make_unique<std::thread>(&GameEngine::GameLoop, this);
    LOG_INFO("GameEngine started");
}

void GameEngine::Stop()
{
    if (!m_running)
        return;

    m_running = false;
    
    if (m_gameThread && m_gameThread->joinable())
    {
        m_gameThread->join();
    }
    m_gameThread.reset();
    
    LOG_INFO("GameEngine stopped");
}

void GameEngine::GameLoop()
{
    auto tickDuration = std::chrono::milliseconds(1000 / m_tickRate);
    
    while (m_running)
    {
        auto frameStart = std::chrono::steady_clock::now();
        
        m_deltaTime = std::chrono::duration<float>(frameStart - m_lastTickTime).count();
        m_lastTickTime = frameStart;

        ProcessNetworkMessages();
        UpdatePlayerMovementAndSync(m_deltaTime);
        ProcessPendingDamageEvents();

        auto& sessionManager = SessionManager::Instance();
        sessionManager.CheckTimeouts();
        
        CleanupDisconnectedPlayers();

        auto sceneIds = SceneManager::Instance().GetAllSceneIds();
        for (SceneId sceneId : sceneIds)
        {
            auto scene = SceneManager::Instance().GetScene(sceneId);
            if (scene)
            {
                scene->Update(m_deltaTime);
            }
        }

        FlushMessageQueue();

        ++m_currentTick;

        auto frameEnd = std::chrono::steady_clock::now();
        auto frameTime = frameEnd - frameStart;
        
        if (frameTime < tickDuration)
        {
            std::this_thread::sleep_for(tickDuration - frameTime);
        }
    }
}

void GameEngine::ProcessNetworkMessages()
{
    NetworkMessage msg;
    while (m_networkQueue.TryPop(msg))
    {
        try
        {
            HandleNetworkMessage(msg.session, msg.packet);
        }
        catch (const std::exception& e)
        {
            LOG_ERROR("Exception processing message: ", e.what());
        }
    }
}

void GameEngine::EnqueueNetworkMessage(std::shared_ptr<Session> session, Packet&& packet)
{
    m_networkQueue.Push(NetworkMessage(session, std::move(packet)));
}

void GameEngine::HandleNetworkMessage(std::shared_ptr<Session> session, Packet& packet)
{
    if (!session)
        return;

    PacketType type = packet.GetType();
    
    switch (type)
    {
    case PacketType::Login:
        HandleLogin(session, packet);
        break;
    case PacketType::MoveStart:
        HandleMoveStart(session, packet);
        break;
    case PacketType::MoveStop:
        HandleMoveStop(session, packet);
        break;
    case PacketType::PositionUpdate:
        HandlePositionUpdate(session, packet);
        break;
    case PacketType::SkillCast:
        HandleSkillCast(session, packet);
        break;
    case PacketType::Disconnect:
        HandleDisconnect(session, packet);
        break;
    default:
        LOG_WARN("Unhandled packet type: ", static_cast<int>(type));
        break;
    }
}

void GameEngine::HandleLogin(std::shared_ptr<Session> session, Packet& packet)
{
    PlayerId playerId;
    std::string playerName;
    packet >> playerId >> playerName;

    LOG_INFO("Player login request: ", playerId, " - ", playerName);

    auto& storage = FileStorage::Instance();
    auto player = storage.LoadPlayer(playerId);
    
    if (!player)
    {
        player = std::make_shared<Player>(playerId);
        player->SetName(playerName);
        player->GetAttributes().SetBase(AttributeType::MaxHP, 100.0f);
        player->GetAttributes().SetCurrentValue(AttributeType::CurrentHP, 100.0f);
        player->GetAttributes().SetBase(AttributeType::Attack, 15.0f);
        player->GetAttributes().SetBase(AttributeType::Defense, 5.0f);
        player->SetPosition(Vector2(100.0f, 100.0f));
    }

    auto scene = SceneManager::Instance().GetScene(1);
    if (scene)
    {
        scene->AddPlayer(player);
        
        std::vector<PlayerId> neighbors;
        scene->OnPlayerEnter(playerId, neighbors);
        
        NotifyPlayerEnter(player, neighbors);
        
        player->SetState(PlayerState::Online);
        player->SetSessionId(session->GetId());
        
        session->SetPlayerId(playerId);
        session->SetPlayer(player);
        session->SetState(SessionState::Authenticated);

        Packet response(PacketType::LoginResponse);
        auto snapshot = player->GetSnapshot();
        response << static_cast<uint8_t>(1) 
                 << snapshot.playerId 
                 << snapshot.name 
                 << snapshot.position 
                 << snapshot.direction 
                 << snapshot.moveSpeed 
                 << static_cast<uint8_t>(snapshot.state)
                 << snapshot.maxHP 
                 << snapshot.currentHP 
                 << snapshot.attack 
                 << snapshot.defense;
        UDPNetwork::Instance().SendTo(session, response);

        SyncPlayersInView(player);
        
        LOG_INFO("Player ", playerId, " logged in successfully");
    }
}

void GameEngine::HandleMoveStart(std::shared_ptr<Session> session, Packet& packet)
{
    Vector2 direction;
    packet >> direction;

    auto player = session->GetPlayer();
    if (!player)
        return;

    player->SetDirection(direction);
    player->SetMoving(true);
    player->SetState(PlayerState::Moving);
    player->SetLastMoveTick(m_currentTick);

    Vector2 pos = player->GetPosition();
    LOG_DEBUG("Player ", player->GetId(), " start moving at (", pos.x, ", ", pos.y, ")");
}

void GameEngine::HandleMoveStop(std::shared_ptr<Session> session, Packet& packet)
{
    auto player = session->GetPlayer();
    if (!player)
        return;

    player->SetMoving(false);
    player->SetState(PlayerState::Online);

    LOG_DEBUG("Player ", player->GetId(), " stopped moving");
}

void GameEngine::HandlePositionUpdate(std::shared_ptr<Session> session, Packet& packet)
{
    Vector2 position;
    packet >> position;

    auto player = session->GetPlayer();
    if (!player)
        return;

    auto scene = SceneManager::Instance().GetScene(player->GetSceneId());
    if (!scene)
        return;

    Vector2 oldPos = player->GetPosition();
    Vector2 clampedPos = scene->GetValidPosition(position, player->GetRadius());

    if (scene->CheckCollision(clampedPos, player->GetRadius(), CollisionLayer::Obstacle))
    {
        LOG_DEBUG("Player ", player->GetId(), " position blocked by collision");
        return;
    }

    std::vector<PlayerId> enterView, leaveView;
    scene->OnPlayerMove(player->GetId(), oldPos, clampedPos, enterView, leaveView);

    std::unordered_set<PlayerId> enterSet(enterView.begin(), enterView.end());
    std::unordered_set<PlayerId> leaveSet(leaveView.begin(), leaveView.end());

    if (!leaveSet.empty())
    {
        NotifyPlayerLeave(player, leaveView, oldPos);
    }

    if (!enterSet.empty())
    {
        NotifyPlayerEnter(player, enterView, clampedPos);
    }

    player->SetPosition(clampedPos);

    std::unordered_set<PlayerId> remainingViewers;
    auto allNearby = scene->GetNearbyPlayers(player->GetId());
    for (PlayerId viewerId : allNearby)
    {
        if (enterSet.count(viewerId) == 0 && leaveSet.count(viewerId) == 0)
        {
            remainingViewers.insert(viewerId);
        }
    }

    if (!remainingViewers.empty())
    {
        SyncPositionToViewers(player, remainingViewers, clampedPos);
    }

    player->ClearPositionDirty();
}

void GameEngine::HandleSkillCast(std::shared_ptr<Session> session, Packet& packet)
{
    SkillId skillId;
    Vector2 targetPos;
    PlayerId targetId;
    packet >> skillId >> targetPos >> targetId;

    auto player = session->GetPlayer();
    if (!player)
        return;

    OnSkillCast(player->GetId(), skillId, targetPos, targetId);
}

void GameEngine::HandleDisconnect(std::shared_ptr<Session> session, Packet& packet)
{
    auto player = session->GetPlayer();
    if (player)
    {
        OnPlayerLogout(player->GetId());
    }
    
    session->SetState(SessionState::Disconnected);
    SessionManager::Instance().RemoveSession(session->GetId());
}

void GameEngine::UpdatePlayerMovementAndSync(float deltaTime)
{
    auto sceneIds = SceneManager::Instance().GetAllSceneIds();
    
    for (SceneId sceneId : sceneIds)
    {
        auto scene = SceneManager::Instance().GetScene(sceneId);
        if (!scene)
            continue;

        auto players = scene->GetAllPlayers();
        for (auto& player : players)
        {
            if (player->IsMoving())
            {
                Vector2 oldPos = player->GetPosition();
                float moveSpeed = player->GetMoveSpeed();
                Vector2 newPos = oldPos + player->GetDirection() * moveSpeed * deltaTime;
                
                newPos = scene->GetValidPosition(newPos, player->GetRadius());
                
                if (!scene->CheckCollision(newPos, player->GetRadius(), CollisionLayer::Obstacle))
                {
                    std::vector<PlayerId> enterView, leaveView;
                    scene->OnPlayerMove(player->GetId(), oldPos, newPos, enterView, leaveView);

                    std::unordered_set<PlayerId> enterSet(enterView.begin(), enterView.end());
                    std::unordered_set<PlayerId> leaveSet(leaveView.begin(), leaveView.end());

                    if (!leaveSet.empty())
                    {
                        NotifyPlayerLeave(player, leaveView, oldPos);
                    }

                    if (!enterSet.empty())
                    {
                        NotifyPlayerEnter(player, enterView, newPos);
                    }

                    player->SetPosition(newPos);

                    std::unordered_set<PlayerId> remainingViewers;
                    auto allNearby = scene->GetNearbyPlayers(player->GetId());
                    for (PlayerId viewerId : allNearby)
                    {
                        if (enterSet.count(viewerId) == 0 && leaveSet.count(viewerId) == 0)
                        {
                            remainingViewers.insert(viewerId);
                        }
                    }

                    if (!remainingViewers.empty())
                    {
                        SyncPositionToViewers(player, remainingViewers, newPos);
                    }

                    player->ClearPositionDirty();
                }
            }
        }
    }
}

void GameEngine::NotifyPlayerEnter(std::shared_ptr<Player> player, 
                                      const std::vector<PlayerId>& neighbors,
                                      const Vector2& currentPosition)
{
    if (!player)
        return;

    Packet enterPacket(PacketType::PlayerEnter);
    auto snapshot = player->GetSnapshot();
    enterPacket << snapshot.playerId 
                << snapshot.name 
                << currentPosition 
                << snapshot.direction 
                << snapshot.moveSpeed 
                << static_cast<uint8_t>(snapshot.state)
                << snapshot.maxHP 
                << snapshot.currentHP 
                << snapshot.attack 
                << snapshot.defense;

    for (PlayerId neighborId : neighbors)
    {
        SendToPlayer(neighborId, enterPacket);
    }
}

void GameEngine::NotifyPlayerEnter(std::shared_ptr<Player> player, const std::vector<PlayerId>& neighbors)
{
    NotifyPlayerEnter(player, neighbors, player->GetPosition());
}

void GameEngine::NotifyPlayerLeave(std::shared_ptr<Player> player, 
                                      const std::vector<PlayerId>& neighbors,
                                      const Vector2& lastPosition)
{
    if (!player)
        return;

    Packet posPacket(PacketType::PositionUpdate);
    posPacket << player->GetId() << lastPosition << player->GetDirection();
    
    for (PlayerId neighborId : neighbors)
    {
        SendToPlayer(neighborId, posPacket);
    }

    Packet leavePacket(PacketType::PlayerLeave);
    leavePacket << player->GetId();

    for (PlayerId neighborId : neighbors)
    {
        SendToPlayer(neighborId, leavePacket);
    }
}

void GameEngine::NotifyPlayerLeave(std::shared_ptr<Player> player, const std::vector<PlayerId>& neighbors)
{
    NotifyPlayerLeave(player, neighbors, player->GetPosition());
}

void GameEngine::SyncPositionToViewers(std::shared_ptr<Player> player, 
                                         const std::unordered_set<PlayerId>& viewers,
                                         const Vector2& position)
{
    if (!player || viewers.empty())
        return;

    Packet posPacket(PacketType::PositionUpdate);
    posPacket << player->GetId() << position << player->GetDirection();

    for (PlayerId viewerId : viewers)
    {
        SendToPlayer(viewerId, posPacket);
    }
}

void GameEngine::SyncPositionToNeighbors(std::shared_ptr<Player> player)
{
    if (!player)
        return;

    auto scene = SceneManager::Instance().GetScene(player->GetSceneId());
    if (!scene)
        return;

    auto neighbors = scene->GetNearbyPlayers(player->GetId());
    std::unordered_set<PlayerId> viewerSet(neighbors.begin(), neighbors.end());
    SyncPositionToViewers(player, viewerSet, player->GetPosition());
}

void GameEngine::SyncPlayersInView(std::shared_ptr<Player> player)
{
    if (!player)
        return;

    auto scene = SceneManager::Instance().GetScene(player->GetSceneId());
    if (!scene)
        return;

    auto neighbors = scene->GetNearbyPlayers(player->GetId());
    
    Packet syncPacket(PacketType::SyncPlayers);
    syncPacket << static_cast<uint16_t>(neighbors.size());
    
    for (PlayerId neighborId : neighbors)
    {
        auto neighbor = scene->GetPlayer(neighborId);
        if (neighbor)
        {
            auto snapshot = neighbor->GetSnapshot();
            syncPacket << snapshot.playerId 
                        << snapshot.name 
                        << snapshot.position 
                        << snapshot.direction 
                        << snapshot.moveSpeed 
                        << static_cast<uint8_t>(snapshot.state)
                        << snapshot.maxHP 
                        << snapshot.currentHP 
                        << snapshot.attack 
                        << snapshot.defense;
        }
    }

    SendToPlayer(player->GetId(), syncPacket);
}

void GameEngine::BroadcastToScene(SceneId sceneId, const Packet& packet, 
                                   PlayerId excludePlayerId)
{
    auto scene = SceneManager::Instance().GetScene(sceneId);
    if (!scene)
        return;

    auto players = scene->GetAllPlayers();
    for (auto& player : players)
    {
        if (player->GetId() != excludePlayerId)
        {
            SendToPlayer(player->GetId(), packet);
        }
    }
}

void GameEngine::SendToPlayer(PlayerId playerId, const Packet& packet)
{
    QueuedPacket queued;
    queued.targetPlayerId = playerId;
    queued.sequence = m_nextSendSequence++;
    queued.packet = packet;
    m_messageQueue.push_back(queued);
}

void GameEngine::FlushMessageQueue()
{
    if (m_messageQueue.empty())
        return;

    for (const auto& queued : m_messageQueue)
    {
        auto session = SessionManager::Instance().GetSessionByPlayerId(queued.targetPlayerId);
        if (session)
        {
            UDPNetwork::Instance().SendTo(session, queued.packet);
        }
    }

    m_messageQueue.clear();
}

void GameEngine::OnPlayerLogin(std::shared_ptr<Session> session, PlayerId playerId, const std::string& playerName)
{
}

void GameEngine::OnPlayerLogout(PlayerId playerId)
{
    auto& sessionManager = SessionManager::Instance();
    auto session = sessionManager.GetSessionByPlayerId(playerId);
    
    if (session)
    {
        auto player = session->GetPlayer();
        if (player)
        {
            auto scene = SceneManager::Instance().GetScene(player->GetSceneId());
            if (scene)
            {
                std::vector<PlayerId> neighbors;
                scene->OnPlayerLeave(playerId, neighbors);
                NotifyPlayerLeave(player, neighbors);
                
                FileStorage::Instance().SavePlayer(player);
                scene->RemovePlayer(playerId);
            }
        }
        
        session->SetState(SessionState::Reconnecting);
        sessionManager.MarkForReconnect(session->GetId());
    }
    
    LOG_INFO("Player ", playerId, " logged out");
}

void GameEngine::CleanupDisconnectedPlayers()
{
    auto& sessionManager = SessionManager::Instance();
    auto sceneIds = SceneManager::Instance().GetAllSceneIds();
    
    std::vector<PlayerId> playersToRemove;
    
    for (SceneId sceneId : sceneIds)
    {
        auto scene = SceneManager::Instance().GetScene(sceneId);
        if (!scene)
            continue;
        
        auto players = scene->GetAllPlayers();
        for (auto& player : players)
        {
            PlayerId playerId = player->GetId();
            auto session = sessionManager.GetSessionByPlayerId(playerId);
            
            if (!session)
            {
                playersToRemove.push_back(playerId);
                continue;
            }
            
            SessionState state = session->GetState();
            if (state == SessionState::Reconnecting || state == SessionState::Disconnected)
            {
                if (state == SessionState::Disconnected || session->IsReconnectWindowExpired())
                {
                    playersToRemove.push_back(playerId);
                }
            }
        }
    }
    
    for (PlayerId playerId : playersToRemove)
    {
        LOG_INFO("Cleaning up disconnected player: ", playerId);
        OnPlayerLogout(playerId);
        
        auto session = sessionManager.GetSessionByPlayerId(playerId);
        if (session)
        {
            sessionManager.RemoveSession(session->GetId());
        }
    }
}

void GameEngine::OnPlayerMoveStart(PlayerId playerId, const Vector2& direction)
{
}

void GameEngine::OnPlayerMoveStop(PlayerId playerId)
{
}

void GameEngine::OnPlayerPositionUpdate(PlayerId playerId, const Vector2& position)
{
}

void GameEngine::QueueDamageEvent(const DamageEvent& event)
{
    m_pendingDamageEvents.push_back(event);
}

void GameEngine::ProcessPendingDamageEvents()
{
    if (m_pendingDamageEvents.empty())
        return;

    auto scene = SceneManager::Instance().GetScene(1);
    if (!scene)
    {
        m_pendingDamageEvents.clear();
        return;
    }

    std::sort(m_pendingDamageEvents.begin(), m_pendingDamageEvents.end(),
        [](const DamageEvent& a, const DamageEvent& b)
        {
            if (a.eventTick != b.eventTick)
                return a.eventTick < b.eventTick;
            if (a.casterId != b.casterId)
                return a.casterId < b.casterId;
            return a.targetId < b.targetId;
        });

    std::unordered_map<PlayerId, std::vector<const DamageEvent*>> targetEvents;
    for (const auto& event : m_pendingDamageEvents)
    {
        targetEvents[event.targetId].push_back(&event);
    }

    for (const auto& pair : targetEvents)
    {
        PlayerId targetId = pair.first;
        auto targetPlayer = scene->GetPlayer(targetId);
        if (!targetPlayer)
            continue;

        if (targetPlayer->GetState() == PlayerState::Dead)
            continue;

        float totalDamage = 0.0f;
        for (const DamageEvent* event : pair.second)
        {
            float defense = targetPlayer->GetAttributes().GetCurrent(AttributeType::Defense);
            float actualDamage = std::max(1.0f, event->damage - defense * 0.5f);
            totalDamage += actualDamage;

            LOG_INFO("Player ", event->casterId, " hits ", targetId, " for ", actualDamage, 
                     " damage (critical: ", event->isCritical, ")");

            Packet hitPacket(PacketType::SkillHit);
            hitPacket << event->casterId << targetId << event->skillId 
                       << actualDamage << static_cast<uint8_t>(event->isCritical ? 1 : 0);
            BroadcastToScene(targetPlayer->GetSceneId(), hitPacket);
        }

        targetPlayer->GetAttributes().ModifyCurrentValue(AttributeType::CurrentHP, -totalDamage);

        float currentHP = targetPlayer->GetAttributes().GetCurrent(AttributeType::CurrentHP);
        if (currentHP <= 0.0f)
        {
            targetPlayer->SetState(PlayerState::Dead);
            LOG_INFO("Player ", targetId, " died after taking ", totalDamage, " total damage");
        }
    }

    m_pendingDamageEvents.clear();
}

void GameEngine::OnSkillCast(PlayerId playerId, SkillId skillId, const Vector2& targetPos, PlayerId targetId)
{
    auto scene = SceneManager::Instance().GetScene(1);
    if (!scene)
        return;

    auto player = scene->GetPlayer(playerId);
    if (!player)
        return;

    auto skill = SkillManager::Instance().GetSkill(skillId);
    if (!skill)
    {
        skill = std::make_shared<Skill>(skillId, "BasicAttack");
        skill->SetDamage(10.0f);
        skill->SetRange(50.0f);
        skill->SetCooldown(1.0f);
    }

    if (m_currentTick - player->GetLastMoveTick() < 10)
    {
        LOG_WARN("Skill on cooldown");
        return;
    }

    float attackPower = player->GetAttributes().GetCurrent(AttributeType::Attack);
    float baseDamage = skill->GetDamage() + attackPower * 0.5f;
    
    float criticalChance = player->GetAttributes().GetCurrent(AttributeType::CriticalRate);
    float criticalMultiplier = player->GetAttributes().GetCurrent(AttributeType::CriticalDamage);
    
    bool isCritical = (static_cast<float>(rand()) / RAND_MAX) < criticalChance;
    float finalDamage = isCritical ? baseDamage * criticalMultiplier : baseDamage;

    Vector2 casterPos = player->GetPosition();
    float skillRange = skill->GetRange();
    float skillRangeSq = skillRange * skillRange;

    std::vector<PlayerId> targets;
    
    if (targetId != INVALID_PLAYER_ID)
    {
        auto targetPlayer = scene->GetPlayer(targetId);
        if (targetPlayer)
        {
            float distSq = casterPos.DistanceSquared(targetPlayer->GetPosition());
            if (distSq <= skillRangeSq + AOI_EPSILON)
            {
                targets.push_back(targetId);
            }
        }
    }
    else
    {
        float distToTargetSq = casterPos.DistanceSquared(targetPos);
        if (distToTargetSq > skillRangeSq + AOI_EPSILON)
        {
            LOG_DEBUG("Target position out of skill range");
            return;
        }
        
        auto nearbyPlayers = scene->GetPlayersInRange(targetPos, 5.0f);
        for (PlayerId nearbyId : nearbyPlayers)
        {
            if (nearbyId == playerId)
                continue;
                
            auto targetPlayer = scene->GetPlayer(nearbyId);
            if (targetPlayer)
            {
                float distSq = casterPos.DistanceSquared(targetPlayer->GetPosition());
                if (distSq <= skillRangeSq + AOI_EPSILON)
                {
                    targets.push_back(nearbyId);
                }
            }
        }
    }

    for (PlayerId hitPlayerId : targets)
    {
        if (hitPlayerId == playerId)
            continue;

        auto targetPlayer = scene->GetPlayer(hitPlayerId);
        if (!targetPlayer)
            continue;

        if (targetPlayer->GetState() == PlayerState::Dead)
            continue;

        float distSq = casterPos.DistanceSquared(targetPlayer->GetPosition());
        if (distSq > skillRangeSq + AOI_EPSILON)
        {
            LOG_DEBUG("Target ", hitPlayerId, " moved out of range during skill cast");
            continue;
        }

        DamageEvent event;
        event.targetId = hitPlayerId;
        event.casterId = playerId;
        event.damage = finalDamage;
        event.isCritical = isCritical;
        event.skillId = skillId;
        event.eventTick = m_currentTick;
        
        QueueDamageEvent(event);
    }
}

void GameEngine::OnBuffApply(PlayerId targetId, BuffId buffId, PlayerId casterId)
{
}
