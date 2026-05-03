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
    SceneId GetSceneId() const { return m_sceneId; }
    void SetSceneId(SceneId id) { m_sceneId = id; }

    const std::string& GetName() const { return m_name; }
    void SetName(const std::string& name) { m_name = name; }

    const Vector2& GetPosition() const { return m_position; }
    void SetPosition(const Vector2& pos) { m_position = pos; m_positionDirty = true; }

    const Vector2& GetDirection() const { return m_direction; }
    void SetDirection(const Vector2& dir) { m_direction = dir.Normalized(); }

    float GetMoveSpeed() const;
    void SetMoveSpeed(float speed) { m_moveSpeed = speed; }

    PlayerState GetState() const { return m_state; }
    void SetState(PlayerState state) { m_state = state; }

    bool IsMoving() const { return m_isMoving; }
    void SetMoving(bool moving) { m_isMoving = moving; }

    float GetRadius() const { return m_radius; }
    void SetRadius(float radius) { m_radius = radius; }

    CollisionLayer GetCollisionLayer() const { return m_collisionLayer; }
    void SetCollisionLayer(CollisionLayer layer) { m_collisionLayer = layer; }

    AttributeComponent& GetAttributes() { return m_attributes; }
    const AttributeComponent& GetAttributes() const { return m_attributes; }

    void AddBuff(std::shared_ptr<Buff> buff);
    void RemoveBuff(BuffId buffId);
    bool HasBuff(BuffId buffId) const;
    void UpdateBuffs(float deltaTime);
    std::vector<std::shared_ptr<Buff>> GetActiveBuffs() const;

    PlayerSnapshot GetSnapshot() const;
    void UpdateFromSnapshot(const PlayerSnapshot& snapshot);

    bool IsPositionDirty() const { return m_positionDirty; }
    void ClearPositionDirty() { m_positionDirty = false; }

    bool IsAttributesDirty() const { return m_attributes.IsDirty(); }
    void ClearAttributesDirty() { m_attributes.ClearDirty(); }

    SessionId GetSessionId() const { return m_sessionId; }
    void SetSessionId(SessionId id) { m_sessionId = id; }

    uint64_t GetLastMoveTick() const { return m_lastMoveTick; }
    void SetLastMoveTick(uint64_t tick) { m_lastMoveTick = tick; }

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

    std::unordered_set<BuffId> m_buffIds;
    mutable std::mutex m_buffMutex;

    uint64_t m_lastMoveTick = 0;
};
