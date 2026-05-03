#pragma once

#include "common/Types.hpp"
#include "game/Player.hpp"
#include "game/AOI.hpp"
#include "core/NonCopyable.hpp"
#include <unordered_map>
#include <memory>
#include <vector>
#include <mutex>

struct SceneBounds
{
    float minX;
    float maxX;
    float minY;
    float maxY;

    SceneBounds() : minX(0.0f), maxX(1000.0f), minY(0.0f), maxY(1000.0f) {}
    SceneBounds(float x1, float x2, float y1, float y2)
        : minX(x1), maxX(x2), minY(y1), maxY(y2) {}

    bool IsInside(const Vector2& pos) const
    {
        return pos.x >= minX && pos.x <= maxX && 
               pos.y >= minY && pos.y <= maxY;
    }

    Vector2 Clamp(const Vector2& pos) const
    {
        return Vector2(
            std::max(minX, std::min(maxX, pos.x)),
            std::max(minY, std::min(maxY, pos.y))
        );
    }
};

struct Obstacle
{
    uint64_t id;
    Vector2 position;
    float radius;
    CollisionLayer layer;

    Obstacle() : id(0), radius(0.0f), layer(CollisionLayer::Obstacle) {}
};

class Scene : private NonCopyable, public std::enable_shared_from_this<Scene>
{
public:
    Scene(SceneId id, const std::string& name, const SceneBounds& bounds);
    ~Scene() = default;

    SceneId GetId() const { return m_id; }
    const std::string& GetName() const { return m_name; }
    const SceneBounds& GetBounds() const { return m_bounds; }

    bool AddPlayer(std::shared_ptr<Player> player);
    bool RemovePlayer(PlayerId playerId);
    std::shared_ptr<Player> GetPlayer(PlayerId playerId);
    size_t GetPlayerCount() const;

    void OnPlayerEnter(PlayerId playerId, std::vector<PlayerId>& outNewNeighbors);
    void OnPlayerLeave(PlayerId playerId, std::vector<PlayerId>& outOldNeighbors);
    
    void OnPlayerMove(PlayerId playerId, const Vector2& oldPos, const Vector2& newPos,
                       std::vector<PlayerId>& outEnterView,
                       std::vector<PlayerId>& outLeaveView);

    std::vector<PlayerId> GetNearbyPlayers(PlayerId playerId) const;
    std::vector<PlayerId> GetPlayersInRange(const Vector2& position, float range) const;
    std::vector<std::shared_ptr<Player>> GetAllPlayers() const;

    bool CheckCollision(const Vector2& position, float radius, 
                        CollisionLayer layer = CollisionLayer::Player) const;
    bool CheckLineOfSight(const Vector2& from, const Vector2& to, 
                           CollisionLayer layer = CollisionLayer::Obstacle) const;
    
    Vector2 GetValidPosition(const Vector2& desiredPos, float radius) const;

    void AddObstacle(const Obstacle& obstacle);
    void RemoveObstacle(uint64_t obstacleId);
    const std::unordered_map<uint64_t, Obstacle>& GetObstacles() const { return m_obstacles; }

    AOIManager& GetAOIManager() { return m_aoiManager; }
    const AOIManager& GetAOIManager() const { return m_aoiManager; }

    void Update(float deltaTime);

private:
    SceneId m_id;
    std::string m_name;
    SceneBounds m_bounds;

    mutable std::mutex m_playerMutex;
    std::unordered_map<PlayerId, std::shared_ptr<Player>> m_players;

    std::unordered_map<uint64_t, Obstacle> m_obstacles;
    mutable std::mutex m_obstacleMutex;

    AOIManager m_aoiManager;
};

class SceneManager : private NonCopyable
{
public:
    static SceneManager& Instance();

    std::shared_ptr<Scene> CreateScene(SceneId id, const std::string& name, 
                                        const SceneBounds& bounds = SceneBounds());
    std::shared_ptr<Scene> GetScene(SceneId id);
    bool RemoveScene(SceneId id);

    std::vector<SceneId> GetAllSceneIds() const;
    size_t GetSceneCount() const;

private:
    SceneManager() = default;
    ~SceneManager() = default;

    mutable std::mutex m_mutex;
    std::unordered_map<SceneId, std::shared_ptr<Scene>> m_scenes;
};
