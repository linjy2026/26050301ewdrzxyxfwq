#include "game/AOI.hpp"
#include "common/Logger.hpp"
#include <cmath>

AOIGrid::AOIGrid(int32_t x, int32_t y)
    : m_gridX(x), m_gridY(y)
{
}

void AOIGrid::AddEntity(PlayerId id)
{
    m_entities.insert(id);
}

void AOIGrid::RemoveEntity(PlayerId id)
{
    m_entities.erase(id);
}

bool AOIGrid::HasEntity(PlayerId id) const
{
    return m_entities.count(id) > 0;
}

AOIManager::AOIManager(float gridSize, float viewDistance)
    : m_gridSize(gridSize), m_viewDistance(viewDistance)
{
}

std::pair<int32_t, int32_t> AOIManager::GetGridCoord(const Vector2& position) const
{
    int32_t gx = static_cast<int32_t>(std::floor(position.x / m_gridSize));
    int32_t gy = static_cast<int32_t>(std::floor(position.y / m_gridSize));
    return {gx, gy};
}

uint64_t PackGridCoord(int32_t x, int32_t y)
{
    return (static_cast<uint64_t>(static_cast<uint32_t>(x)) << 32) | 
           static_cast<uint32_t>(y);
}

std::shared_ptr<AOIGrid> AOIManager::GetOrCreateGrid(int32_t gx, int32_t gy)
{
    uint64_t key = PackGridCoord(gx, gy);
    auto it = m_grids.find(key);
    if (it != m_grids.end())
    {
        return it->second;
    }
    
    auto grid = std::make_shared<AOIGrid>(gx, gy);
    m_grids[key] = grid;
    return grid;
}

std::shared_ptr<AOIGrid> AOIManager::GetGrid(int32_t gx, int32_t gy) const
{
    uint64_t key = PackGridCoord(gx, gy);
    auto it = m_grids.find(key);
    return (it != m_grids.end()) ? it->second : nullptr;
}

void AOIManager::GetSurroundingGrids(int32_t gx, int32_t gy, 
                                       std::vector<std::shared_ptr<AOIGrid>>& outGrids) const
{
    outGrids.clear();
    
    for (int32_t dx = -1; dx <= 1; ++dx)
    {
        for (int32_t dy = -1; dy <= 1; ++dy)
        {
            auto grid = GetGrid(gx + dx, gy + dy);
            if (grid)
            {
                outGrids.push_back(grid);
            }
        }
    }
}

void AOIManager::GetGridRange(const Vector2& position, float range,
                               int32_t& outMinX, int32_t& outMaxX,
                               int32_t& outMinY, int32_t& outMaxY) const
{
    Vector2 minPos(position.x - range, position.y - range);
    Vector2 maxPos(position.x + range, position.y + range);
    
    auto minGrid = GetGridCoord(minPos);
    auto maxGrid = GetGridCoord(maxPos);
    
    outMinX = minGrid.first;
    outMaxX = maxGrid.first;
    outMinY = minGrid.second;
    outMaxY = maxGrid.second;
}

void AOIManager::OnEnter(PlayerId id, const Vector2& position)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    
    auto [gx, gy] = GetGridCoord(position);
    auto grid = GetOrCreateGrid(gx, gy);
    grid->AddEntity(id);
    m_entityGrids[id] = {gx, gy};
}

void AOIManager::OnLeave(PlayerId id)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    
    auto it = m_entityGrids.find(id);
    if (it == m_entityGrids.end())
        return;
    
    int32_t gx = it->second.first;
    int32_t gy = it->second.second;
    
    auto grid = GetGrid(gx, gy);
    if (grid)
    {
        grid->RemoveEntity(id);
        if (grid->GetEntityCount() == 0)
        {
            uint64_t key = PackGridCoord(gx, gy);
            m_grids.erase(key);
        }
    }
    
    m_entityGrids.erase(it);
}

void AOIManager::OnMove(PlayerId id, const Vector2& oldPos, const Vector2& newPos,
                         std::vector<PlayerId>& outEnterView,
                         std::vector<PlayerId>& outLeaveView)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    
    auto [oldGx, oldGy] = GetGridCoord(oldPos);
    auto [newGx, newGy] = GetGridCoord(newPos);
    
    outEnterView.clear();
    outLeaveView.clear();
    
    if (oldGx == newGx && oldGy == newGy)
    {
        return;
    }
    
    std::unordered_set<PlayerId> oldNeighbors;
    for (int32_t dx = -1; dx <= 1; ++dx)
    {
        for (int32_t dy = -1; dy <= 1; ++dy)
        {
            auto grid = GetGrid(oldGx + dx, oldGy + dy);
            if (grid)
            {
                for (PlayerId neighborId : grid->GetEntities())
                {
                    if (neighborId != id)
                    {
                        oldNeighbors.insert(neighborId);
                    }
                }
            }
        }
    }
    
    auto oldGrid = GetGrid(oldGx, oldGy);
    if (oldGrid)
    {
        oldGrid->RemoveEntity(id);
        if (oldGrid->GetEntityCount() == 0)
        {
            uint64_t key = PackGridCoord(oldGx, oldGy);
            m_grids.erase(key);
        }
    }
    
    auto newGrid = GetOrCreateGrid(newGx, newGy);
    newGrid->AddEntity(id);
    m_entityGrids[id] = {newGx, newGy};
    
    std::unordered_set<PlayerId> newNeighbors;
    for (int32_t dx = -1; dx <= 1; ++dx)
    {
        for (int32_t dy = -1; dy <= 1; ++dy)
        {
            auto grid = GetGrid(newGx + dx, newGy + dy);
            if (grid)
            {
                for (PlayerId neighborId : grid->GetEntities())
                {
                    if (neighborId != id)
                    {
                        newNeighbors.insert(neighborId);
                    }
                }
            }
        }
    }
    
    for (PlayerId neighborId : newNeighbors)
    {
        if (oldNeighbors.count(neighborId) == 0)
        {
            outEnterView.push_back(neighborId);
        }
    }
    
    for (PlayerId neighborId : oldNeighbors)
    {
        if (newNeighbors.count(neighborId) == 0)
        {
            outLeaveView.push_back(neighborId);
        }
    }
}

std::vector<PlayerId> AOIManager::GetNearbyPlayers(PlayerId id) const
{
    std::lock_guard<std::mutex> lock(m_mutex);
    
    auto it = m_entityGrids.find(id);
    if (it == m_entityGrids.end())
    {
        return {};
    }
    
    int32_t gx = it->second.first;
    int32_t gy = it->second.second;
    
    std::vector<PlayerId> result;
    for (int32_t dx = -1; dx <= 1; ++dx)
    {
        for (int32_t dy = -1; dy <= 1; ++dy)
        {
            auto grid = GetGrid(gx + dx, gy + dy);
            if (grid)
            {
                for (PlayerId neighborId : grid->GetEntities())
                {
                    if (neighborId != id)
                    {
                        result.push_back(neighborId);
                    }
                }
            }
        }
    }
    
    return result;
}

std::vector<PlayerId> AOIManager::GetPlayersInRange(const Vector2& position, float range) const
{
    std::lock_guard<std::mutex> lock(m_mutex);
    
    float rangeSq = range * range;
    int32_t minX, maxX, minY, maxY;
    GetGridRange(position, range, minX, maxX, minY, maxY);
    
    std::vector<PlayerId> result;
    
    for (int32_t gx = minX; gx <= maxX; ++gx)
    {
        for (int32_t gy = minY; gy <= maxY; ++gy)
        {
            auto grid = GetGrid(gx, gy);
            if (grid)
            {
                for (PlayerId id : grid->GetEntities())
                {
                    auto entityIt = m_entityGrids.find(id);
                    if (entityIt != m_entityGrids.end())
                    {
                        Vector2 gridCenter(
                            (entityIt->second.first + 0.5f) * m_gridSize,
                            (entityIt->second.second + 0.5f) * m_gridSize
                        );
                        
                        if (position.DistanceSquared(gridCenter) <= rangeSq)
                        {
                            result.push_back(id);
                        }
                    }
                }
            }
        }
    }
    
    return result;
}

std::vector<PlayerId> AOIManager::GetNineGridPlayers(const Vector2& position) const
{
    std::lock_guard<std::mutex> lock(m_mutex);
    
    auto [gx, gy] = GetGridCoord(position);
    
    std::vector<PlayerId> result;
    for (int32_t dx = -1; dx <= 1; ++dx)
    {
        for (int32_t dy = -1; dy <= 1; ++dy)
        {
            auto grid = GetGrid(gx + dx, gy + dy);
            if (grid)
            {
                for (PlayerId id : grid->GetEntities())
                {
                    result.push_back(id);
                }
            }
        }
    }
    
    return result;
}

size_t AOIManager::GetTotalEntities() const
{
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_entityGrids.size();
}

void AOIManager::Clear()
{
    std::lock_guard<std::mutex> lock(m_mutex);
    m_grids.clear();
    m_entityGrids.clear();
}
