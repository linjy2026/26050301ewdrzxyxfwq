#pragma once

#include "common/Types.hpp"
#include "core/NonCopyable.hpp"
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include <mutex>

class AOIGrid
{
public:
    AOIGrid(int32_t x, int32_t y);
    ~AOIGrid() = default;

    int32_t GetGridX() const { return m_gridX; }
    int32_t GetGridY() const { return m_gridY; }

    void AddEntity(PlayerId id);
    void RemoveEntity(PlayerId id);
    bool HasEntity(PlayerId id) const;
    const std::unordered_set<PlayerId>& GetEntities() const { return m_entities; }
    size_t GetEntityCount() const { return m_entities.size(); }

private:
    int32_t m_gridX;
    int32_t m_gridY;
    std::unordered_set<PlayerId> m_entities;
};

constexpr float AOI_EPSILON = 0.001f;

class AOIManager : private NonCopyable
{
public:
    AOIManager(float gridSize = AOI_GRID_SIZE, float viewDistance = AOI_VIEW_DISTANCE);
    ~AOIManager() = default;

    std::pair<int32_t, int32_t> GetGridCoord(const Vector2& position) const;
    
    void OnEnter(PlayerId id, const Vector2& position);
    void OnLeave(PlayerId id);
    void OnMove(PlayerId id, const Vector2& oldPos, const Vector2& newPos,
                std::vector<PlayerId>& outEnterView,
                std::vector<PlayerId>& outLeaveView);

    std::vector<PlayerId> GetNearbyPlayers(PlayerId id) const;
    std::vector<PlayerId> GetPlayersInRange(const Vector2& position, float range) const;
    bool IsInView(const Vector2& posA, const Vector2& posB) const;

    std::vector<PlayerId> GetNineGridPlayers(const Vector2& position) const;
    Vector2 GetEntityPosition(PlayerId id) const;

    void SetGridSize(float size) { m_gridSize = size; }
    float GetGridSize() const { return m_gridSize; }
    
    void SetViewDistance(float distance) { m_viewDistance = distance; }
    float GetViewDistance() const { return m_viewDistance; }

    size_t GetTotalEntities() const;
    void Clear();

private:
    std::shared_ptr<AOIGrid> GetOrCreateGrid(int32_t gx, int32_t gy);
    std::shared_ptr<AOIGrid> GetGrid(int32_t gx, int32_t gy) const;
    
    void GetSurroundingGrids(int32_t gx, int32_t gy, 
                              std::vector<std::shared_ptr<AOIGrid>>& outGrids) const;

    void GetGridRange(const Vector2& position, float range,
                       int32_t& outMinX, int32_t& outMaxX,
                       int32_t& outMinY, int32_t& outMaxY) const;

    void GetPlayersInRangeInternal(const Vector2& position, float range,
                                     std::unordered_set<PlayerId>& outPlayers,
                                     PlayerId excludeId = INVALID_PLAYER_ID) const;

    float m_gridSize;
    float m_viewDistance;
    float m_viewDistanceSquared;

    mutable std::mutex m_mutex;
    std::unordered_map<uint64_t, std::shared_ptr<AOIGrid>> m_grids;
    std::unordered_map<PlayerId, std::pair<int32_t, int32_t>> m_entityGrids;
    std::unordered_map<PlayerId, Vector2> m_entityPositions;
};
