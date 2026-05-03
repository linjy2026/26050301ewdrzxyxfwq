#include "game/Player.hpp"
#include "game/Buff.hpp"
#include "common/Logger.hpp"

Player::Player(PlayerId id)
    : m_id(id)
{
    m_direction = Vector2(0, 1);
}

float Player::GetMoveSpeed() const
{
    float speedBonus = m_attributes.GetCurrent(AttributeType::Speed);
    return m_moveSpeed * (speedBonus / DEFAULT_MOVE_SPEED);
}

void Player::AddBuff(std::shared_ptr<Buff> buff)
{
    if (!buff)
        return;

    std::lock_guard<std::mutex> lock(m_buffMutex);
    
    BuffId buffId = buff->GetId();
    if (m_buffIds.count(buffId) > 0)
    {
        LOG_WARN("Buff ", buffId, " already exists on player ", m_id);
        return;
    }

    m_buffIds.insert(buffId);
    buff->OnApply(shared_from_this());
}

void Player::RemoveBuff(BuffId buffId)
{
    std::lock_guard<std::mutex> lock(m_buffMutex);
    
    auto it = m_buffIds.find(buffId);
    if (it != m_buffIds.end())
    {
        m_buffIds.erase(it);
    }
}

bool Player::HasBuff(BuffId buffId) const
{
    std::lock_guard<std::mutex> lock(m_buffMutex);
    return m_buffIds.count(buffId) > 0;
}

void Player::UpdateBuffs(float deltaTime)
{
    std::lock_guard<std::mutex> lock(m_buffMutex);
    
    for (auto it = m_buffIds.begin(); it != m_buffIds.end();)
    {
        BuffId buffId = *it;
        auto buff = BuffManager::Instance().GetBuff(buffId);
        
        if (buff)
        {
            buff->OnUpdate(shared_from_this(), deltaTime);
            
            if (buff->IsExpired())
            {
                buff->OnRemove(shared_from_this());
                it = m_buffIds.erase(it);
                continue;
            }
        }
        else
        {
            it = m_buffIds.erase(it);
            continue;
        }
        ++it;
    }
}

std::vector<std::shared_ptr<Buff>> Player::GetActiveBuffs() const
{
    std::vector<std::shared_ptr<Buff>> buffs;
    
    std::lock_guard<std::mutex> lock(m_buffMutex);
    for (BuffId buffId : m_buffIds)
    {
        auto buff = BuffManager::Instance().GetBuff(buffId);
        if (buff)
        {
            buffs.push_back(buff);
        }
    }
    
    return buffs;
}

PlayerSnapshot Player::GetSnapshot() const
{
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

    m_name = snapshot.name;
    m_position = snapshot.position;
    m_direction = snapshot.direction;
    m_moveSpeed = snapshot.moveSpeed;
    m_state = snapshot.state;
    m_positionDirty = true;
}
