#pragma once

#include <cstdint>
#include <string>
#include <memory>
#include <vector>
#include <unordered_map>
#include <mutex>
#include <functional>

using PlayerId = uint64_t;
using SceneId = uint32_t;
using SkillId = uint32_t;
using BuffId = uint32_t;
using SessionId = uint64_t;

constexpr PlayerId INVALID_PLAYER_ID = 0;
constexpr SceneId INVALID_SCENE_ID = 0;
constexpr SkillId INVALID_SKILL_ID = 0;
constexpr BuffId INVALID_BUFF_ID = 0;
constexpr SessionId INVALID_SESSION_ID = 0;

struct Vector2
{
    float x;
    float y;

    Vector2() : x(0.0f), y(0.0f) {}
    Vector2(float x_, float y_) : x(x_), y(y_) {}

    Vector2 operator+(const Vector2& other) const { return Vector2(x + other.x, y + other.y); }
    Vector2 operator-(const Vector2& other) const { return Vector2(x - other.x, y - other.y); }
    Vector2 operator*(float scalar) const { return Vector2(x * scalar, y * scalar); }
    bool operator==(const Vector2& other) const { return x == other.x && y == other.y; }
    bool operator!=(const Vector2& other) const { return !(*this == other); }

    float LengthSquared() const { return x * x + y * y; }
    float Length() const;
    float DistanceSquared(const Vector2& other) const;
    float Distance(const Vector2& other) const;
    Vector2 Normalized() const;
};

enum class AttributeType
{
    MaxHP,
    CurrentHP,
    MaxMP,
    CurrentMP,
    Attack,
    Defense,
    Speed,
    CriticalRate,
    CriticalDamage
};

enum class PacketType : uint16_t
{
    None = 0,
    Heartbeat = 1,
    Login = 2,
    LoginResponse = 3,
    PlayerEnter = 4,
    PlayerLeave = 5,
    MoveStart = 6,
    MoveStop = 7,
    PositionUpdate = 8,
    SkillCast = 9,
    SkillHit = 10,
    BuffAdd = 11,
    BuffRemove = 12,
    SyncPlayers = 13,
    Disconnect = 14
};

enum class PlayerState
{
    Offline,
    Online,
    Moving,
    Attacking,
    Dead
};

enum class CollisionLayer
{
    None = 0,
    Player = 1,
    Monster = 2,
    Obstacle = 4
};

inline CollisionLayer operator|(CollisionLayer a, CollisionLayer b)
{
    return static_cast<CollisionLayer>(static_cast<int>(a) | static_cast<int>(b));
}

inline bool operator&(CollisionLayer a, CollisionLayer b)
{
    return (static_cast<int>(a) & static_cast<int>(b)) != 0;
}

constexpr uint16_t MAX_PACKET_SIZE = 4096;
constexpr uint16_t PACKET_HEADER_SIZE = 8;
constexpr uint32_t HEARTBEAT_INTERVAL_MS = 5000;
constexpr uint32_t HEARTBEAT_TIMEOUT_MS = 15000;
constexpr uint32_t RECONNECT_WINDOW_MS = 30000;

constexpr float DEFAULT_MOVE_SPEED = 5.0f;
constexpr float AOI_GRID_SIZE = 20.0f;
constexpr float AOI_VIEW_DISTANCE = 60.0f;
