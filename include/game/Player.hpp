#pragma once

#include "common/Types.hpp"
#include "game/Attribute.hpp"
#include "core/NonCopyable.hpp"
#include <memory>
#include <string>
#include <vector>
#include <mutex>
#include <unordered_set>

class Buff;

struct PlayerSnapshot
{
    PlayerId playerId;
    std::string name;
    Vector2 position;
    Vector2 direction;
    float moveSpeed;
    PlayerState state;
    float maxHP;
    float currentHP;
    float attack;
    float defense;

    PlayerSnapshot()
        : playerId(INVALID_PLAYER_ID), moveSpeed(DEFAULT_MOVE_SPEED),
          state(PlayerState::Offline), maxHP(0), currentHP(0),
          attack(0), defense(0) {}
};

class Player : public std::enable_shared_from_this<Player>, private NonCopyable
{
public:
    explicit Player(PlayerId id);
    ~Player() = default;

    PlayerId GetId() const { return m_id; }
    
    SceneId GetSceneId() const;
    void SetSceneId(SceneId id);

    const std::string& GetName() const;
    void SetName(const std::string& name);

    Vector2 GetPosition() const;
    void SetPosition(const Vector2& pos);

    Vector2 GetDirection() const;
    void SetDirection(const Vector2& dir);

    float GetMoveSpeed() const;
    void SetMoveSpeed(float speed);

    PlayerState GetState() const;
    void SetState(PlayerState state);

    bool IsMoving() const;
    void SetMoving(bool moving);

    float GetRadius() const;
    void SetRadius(float radius);

    CollisionLayer GetCollisionLayer() const;
    void SetCollisionLayer(CollisionLayer layer);

    AttributeComponent& GetAttributes() { return m_attributes; }
    const AttributeComponent& GetAttributes() const { return m_attributes; }

    void AddBuff(std::shared_ptr<Buff> buff);
    void RemoveBuff(BuffId buffId);
    bool HasBuff(BuffId buffId) const;
    void UpdateBuffs(float deltaTime);
    std::vector<std::shared_ptr<Buff>> GetActiveBuffs() const;
    int32_t GetBuffStacks(BuffId buffId) const;
    float GetBuffRemainingTime(BuffId buffId) const;

    PlayerSnapshot GetSnapshot() const;
    void UpdateFromSnapshot(const PlayerSnapshot& snapshot);

    bool IsPositionDirty() const;
    void ClearPositionDirty();

    bool IsAttributesDirty() const { return m_attributes.IsDirty(); }
    void ClearAttributesDirty() { m_attributes.ClearDirty(); }

    SessionId GetSessionId() const;
    void SetSessionId(SessionId id);

    uint64_t GetLastMoveTick() const;
    void SetLastMoveTick(uint64_t tick);

private:
    PlayerId m_id;
    SceneId m_sceneId = INVALID_SCENE_ID;
    SessionId m_sessionId = INVALID_SESSION_ID;
    std::string m_name;

    Vector2 m_position;
    Vector2 m_direction;
    float m_moveSpeed = DEFAULT_MOVE_SPEED;
    float m_radius = 0.5f;

    PlayerState m_state = PlayerState::Offline;
    bool m_isMoving = false;
    bool m_positionDirty = true;

    CollisionLayer m_collisionLayer = CollisionLayer::Player;
    AttributeComponent m_attributes;

    std::unordered_map<BuffId, std::shared_ptr<Buff>> m_activeBuffs;

    uint64_t m_lastMoveTick = 0;
    
    mutable std::recursive_mutex m_mutex;
};
