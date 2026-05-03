#include "game/Scene.hpp"
#include "game/AOI.hpp"
#include "common/Logger.hpp"
#include <cmath>

Scene::Scene(SceneId id, const std::string& name, const SceneBounds& bounds)
    : m_id(id), m_name(name), m_bounds(bounds)
{
}

bool Scene::AddPlayer(std::shared_ptr<Player> player)
{
    if (!player)
        return false;

    std::lock_guard<std::mutex> lock(m_playerMutex);
    
    PlayerId playerId = player->GetId();
    if (m_players.count(playerId) > 0)
    {
        LOG_WARN("Player ", playerId, " already in scene ", m_id);
        return false;
    }

    m_players[playerId] = player;
    player->SetSceneId(m_id);
    
    return true;
}

bool Scene::RemovePlayer(PlayerId playerId)
{
    std::lock_guard<std::mutex> lock(m_playerMutex);
    
    auto it = m_players.find(playerId);
    if (it == m_players.end())
        return false;

    it->second->SetSceneId(INVALID_SCENE_ID);
    m_players.erase(it);
    
    return true;
}

std::shared_ptr<Player> Scene::GetPlayer(PlayerId playerId)
{
    std::lock_guard<std::mutex> lock(m_playerMutex);
    
    auto it = m_players.find(playerId);
    return (it != m_players.end()) ? it->second : nullptr;
}

size_t Scene::GetPlayerCount() const
{
    std::lock_guard<std::mutex> lock(m_playerMutex);
    return m_players.size();
}

void Scene::OnPlayerEnter(PlayerId playerId, std::vector<PlayerId>& outNewNeighbors)
{
    auto player = GetPlayer(playerId);
    if (!player)
        return;

    m_aoiManager.OnEnter(playerId, player->GetPosition());
    outNewNeighbors = m_aoiManager.GetNearbyPlayers(playerId);
}

void Scene::OnPlayerLeave(PlayerId playerId, std::vector<PlayerId>& outOldNeighbors)
{
    outOldNeighbors = m_aoiManager.GetNearbyPlayers(playerId);
    m_aoiManager.OnLeave(playerId);
}

void Scene::OnPlayerMove(PlayerId playerId, const Vector2& oldPos, const Vector2& newPos,
                          std::vector<PlayerId>& outEnterView,
                          std::vector<PlayerId>& outLeaveView)
{
    m_aoiManager.OnMove(playerId, oldPos, newPos, outEnterView, outLeaveView);
}

std::vector<PlayerId> Scene::GetNearbyPlayers(PlayerId playerId) const
{
    return m_aoiManager.GetNearbyPlayers(playerId);
}

std::vector<PlayerId> Scene::GetPlayersInRange(const Vector2& position, float range) const
{
    return m_aoiManager.GetPlayersInRange(position, range);
}

std::vector<std::shared_ptr<Player>> Scene::GetAllPlayers() const
{
    std::lock_guard<std::mutex> lock(m_playerMutex);
    
    std::vector<std::shared_ptr<Player>> players;
    players.reserve(m_players.size());
    
    for (const auto& pair : m_players)
    {
        players.push_back(pair.second);
    }
    
    return players;
}

bool Scene::CheckCollision(const Vector2& position, float radius, CollisionLayer layer) const
{
    std::lock_guard<std::mutex> lock(m_obstacleMutex);
    
    float radiusWithEpsilon = radius + AOI_EPSILON;
    
    for (const auto& pair : m_obstacles)
    {
        const Obstacle& obstacle = pair.second;
        if (obstacle.layer & layer)
        {
            float distSq = position.DistanceSquared(obstacle.position);
            float combinedRadius = radiusWithEpsilon + obstacle.radius;
            float combinedRadiusSq = combinedRadius * combinedRadius;
            
            if (distSq <= combinedRadiusSq + AOI_EPSILON)
            {
                return true;
            }
        }
    }
    
    return false;
}

bool Scene::CheckLineOfSight(const Vector2& from, const Vector2& to, 
                              CollisionLayer layer) const
{
    std::lock_guard<std::mutex> lock(m_obstacleMutex);
    
    Vector2 direction = to - from;
    float distance = direction.Length();
    
    if (distance <= AOI_EPSILON)
        return true;
    
    direction = direction.Normalized();
    
    float stepSize = 0.5f;
    int steps = static_cast<int>(distance / stepSize);
    
    for (int i = 0; i <= steps; ++i)
    {
        float t = static_cast<float>(i) * stepSize / distance;
        t = std::min(1.0f, std::max(0.0f, t));
        Vector2 pos = from + direction * (t * distance);
        
        for (const auto& pair : m_obstacles)
        {
            const Obstacle& obstacle = pair.second;
            if (obstacle.layer & layer)
            {
                float distSq = pos.DistanceSquared(obstacle.position);
                float radiusSq = obstacle.radius * obstacle.radius;
                
                if (distSq <= radiusSq + AOI_EPSILON)
                {
                    return false;
                }
            }
        }
    }
    
    return true;
}

Vector2 Scene::GetValidPosition(const Vector2& desiredPos, float radius) const
{
    Vector2 result = m_bounds.Clamp(desiredPos);
    
    if (!CheckCollision(result, radius))
    {
        return result;
    }
    
    float step = 1.0f;
    for (int i = 1; i < 10; ++i)
    {
        for (int angle = 0; angle < 360; angle += 45)
        {
            float rad = angle * 3.14159f / 180.0f;
            Vector2 offset(std::cos(rad) * step * i, std::sin(rad) * step * i);
            Vector2 testPos = desiredPos + offset;
            testPos = m_bounds.Clamp(testPos);
            
            if (!CheckCollision(testPos, radius))
            {
                return testPos;
            }
        }
    }
    
    return result;
}

void Scene::AddObstacle(const Obstacle& obstacle)
{
    std::lock_guard<std::mutex> lock(m_obstacleMutex);
    m_obstacles[obstacle.id] = obstacle;
}

void Scene::RemoveObstacle(uint64_t obstacleId)
{
    std::lock_guard<std::mutex> lock(m_obstacleMutex);
    m_obstacles.erase(obstacleId);
}

void Scene::Update(float deltaTime)
{
    auto players = GetAllPlayers();
    for (auto& player : players)
    {
        if (player->GetState() == PlayerState::Online)
        {
            player->UpdateBuffs(deltaTime);
        }
    }
}

SceneManager& SceneManager::Instance()
{
    static SceneManager instance;
    return instance;
}

std::shared_ptr<Scene> SceneManager::CreateScene(SceneId id, const std::string& name, 
                                                   const SceneBounds& bounds)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    
    auto it = m_scenes.find(id);
    if (it != m_scenes.end())
    {
        LOG_WARN("Scene ", id, " already exists");
        return it->second;
    }
    
    auto scene = std::make_shared<Scene>(id, name, bounds);
    m_scenes[id] = scene;
    
    LOG_INFO("Created scene: ", id, " - ", name);
    return scene;
}

std::shared_ptr<Scene> SceneManager::GetScene(SceneId id)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    
    auto it = m_scenes.find(id);
    return (it != m_scenes.end()) ? it->second : nullptr;
}

bool SceneManager::RemoveScene(SceneId id)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    
    auto it = m_scenes.find(id);
    if (it == m_scenes.end())
        return false;
    
    m_scenes.erase(it);
    LOG_INFO("Removed scene: ", id);
    return true;
}

std::vector<SceneId> SceneManager::GetAllSceneIds() const
{
    std::lock_guard<std::mutex> lock(m_mutex);
    
    std::vector<SceneId> ids;
    ids.reserve(m_scenes.size());
    
    for (const auto& pair : m_scenes)
    {
        ids.push_back(pair.first);
    }
    
    return ids;
}

size_t SceneManager::GetSceneCount() const
{
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_scenes.size();
}
