#include "game/Player.hpp"
#include "game/Buff.hpp"
#include "common/Logger.hpp"

Player::Player(PlayerId id)
    : m_id(id)
{
    m_direction = Vector2(0, 1);
}

SceneId Player::GetSceneId() const
{
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    return m_sceneId;
}

void Player::SetSceneId(SceneId id)
{
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    m_sceneId = id;
}

const std::string& Player::GetName() const
{
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    return m_name;
}

void Player::SetName(const std::string& name)
{
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    m_name = name;
}

Vector2 Player::GetPosition() const
{
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    return m_position;
}

void Player::SetPosition(const Vector2& pos)
{
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    m_position = pos;
    m_positionDirty = true;
}

Vector2 Player::GetDirection() const
{
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    return m_direction;
}

void Player::SetDirection(const Vector2& dir)
{
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    m_direction = dir.Normalized();
}

float Player::GetMoveSpeed() const
{
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    float speedBonus = m_attributes.GetCurrent(AttributeType::Speed);
    return m_moveSpeed * (speedBonus / DEFAULT_MOVE_SPEED);
}

void Player::SetMoveSpeed(float speed)
{
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    m_moveSpeed = speed;
}

PlayerState Player::GetState() const
{
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    return m_state;
}

void Player::SetState(PlayerState state)
{
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    m_state = state;
}

bool Player::IsMoving() const
{
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    return m_isMoving;
}

void Player::SetMoving(bool moving)
{
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    m_isMoving = moving;
}

float Player::GetRadius() const
{
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    return m_radius;
}

void Player::SetRadius(float radius)
{
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    m_radius = radius;
}

CollisionLayer Player::GetCollisionLayer() const
{
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    return m_collisionLayer;
}

void Player::SetCollisionLayer(CollisionLayer layer)
{
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    m_collisionLayer = layer;
}

bool Player::IsPositionDirty() const
{
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    return m_positionDirty;
}

void Player::ClearPositionDirty()
{
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    m_positionDirty = false;
}

SessionId Player::GetSessionId() const
{
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    return m_sessionId;
}

void Player::SetSessionId(SessionId id)
{
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    m_sessionId = id;
}

uint64_t Player::GetLastMoveTick() const
{
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    return m_lastMoveTick;
}

void Player::SetLastMoveTick(uint64_t tick)
{
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    m_lastMoveTick = tick;
}

void Player::AddBuff(std::shared_ptr<Buff> buff)
{
    if (!buff)
        return;

    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    
    BuffId buffId = buff->GetId();
    auto it = m_activeBuffs.find(buffId);
    
    if (it != m_activeBuffs.end())
    {
        auto existingBuff = it->second;
        
        if (existingBuff->IsExpired())
        {
            LOG_DEBUG("Buff ", buffId, " is expired, replacing with new one");
            existingBuff->OnRemove(shared_from_this());
            m_activeBuffs.erase(it);
        }
        else
        {
            BuffStackType stackType = existingBuff->GetStackType();
            
            switch (stackType)
            {
            case BuffStackType::None:
                LOG_DEBUG("Buff ", buffId, " already exists, stack type is None - ignoring");
                return;
                
            case BuffStackType::Refresh:
                LOG_DEBUG("Buff ", buffId, " already exists, refreshing duration");
                existingBuff->Refresh();
                return;
                
            case BuffStackType::Stack:
                LOG_DEBUG("Buff ", buffId, " already exists, stacking");
                if (existingBuff->GetCurrentStacks() < existingBuff->GetMaxStacks())
                {
                    existingBuff->OnRemove(shared_from_this());
                    existingBuff->Stack();
                    existingBuff->OnApply(shared_from_this());
                }
                else
                {
                    existingBuff->Refresh();
                }
                return;
                
            case BuffStackType::Replace:
                LOG_DEBUG("Buff ", buffId, " already exists, replacing");
                existingBuff->OnRemove(shared_from_this());
                m_activeBuffs.erase(it);
                break;
            }
        }
    }
    
    LOG_INFO("Adding new buff ", buffId, " to player ", m_id);
    m_activeBuffs[buffId] = buff;
    buff->OnApply(shared_from_this());
}

void Player::RemoveBuff(BuffId buffId)
{
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    
    auto it = m_activeBuffs.find(buffId);
    if (it != m_activeBuffs.end())
    {
        it->second->OnRemove(shared_from_this());
        m_activeBuffs.erase(it);
    }
}

bool Player::HasBuff(BuffId buffId) const
{
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    return m_activeBuffs.count(buffId) > 0;
}

int32_t Player::GetBuffStacks(BuffId buffId) const
{
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    auto it = m_activeBuffs.find(buffId);
    if (it != m_activeBuffs.end())
    {
        return it->second->GetCurrentStacks();
    }
    return 0;
}

float Player::GetBuffRemainingTime(BuffId buffId) const
{
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    auto it = m_activeBuffs.find(buffId);
    if (it != m_activeBuffs.end())
    {
        return it->second->GetRemainingTime();
    }
    return 0.0f;
}

void Player::UpdateBuffs(float deltaTime)
{
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    
    for (auto it = m_activeBuffs.begin(); it != m_activeBuffs.end();)
    {
        auto buff = it->second;
        
        buff->OnUpdate(shared_from_this(), deltaTime);
        
        if (buff->IsExpired())
        {
            buff->OnRemove(shared_from_this());
            it = m_activeBuffs.erase(it);
        }
        else
        {
            ++it;
        }
    }
}

std::vector<std::shared_ptr<Buff>> Player::GetActiveBuffs() const
{
    std::vector<std::shared_ptr<Buff>> buffs;
    
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    for (const auto& pair : m_activeBuffs)
    {
        if (pair.second)
        {
            buffs.push_back(pair.second);
        }
    }
    
    return buffs;
}

PlayerSnapshot Player::GetSnapshot() const
{
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    
    PlayerSnapshot snapshot;
    snapshot.playerId = m_id;
    snapshot.name = m_name;
    snapshot.position = m_position;
    snapshot.direction = m_direction;
    snapshot.moveSpeed = GetMoveSpeed();
    snapshot.state = m_state;
    snapshot.maxHP = m_attributes.GetCurrent(AttributeType::MaxHP);
    snapshot.currentHP = m_attributes.GetCurrent(AttributeType::CurrentHP);
    snapshot.attack = m_attributes.GetCurrent(AttributeType::Attack);
    snapshot.defense = m_attributes.GetCurrent(AttributeType::Defense);
    return snapshot;
}

void Player::UpdateFromSnapshot(const PlayerSnapshot& snapshot)
{
    if (snapshot.playerId != m_id)
        return;

    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    
    m_name = snapshot.name;
    m_position = snapshot.position;
    m_direction = snapshot.direction;
    m_moveSpeed = snapshot.moveSpeed;
    m_state = snapshot.state;
    m_positionDirty = true;
}
