#include "game/Buff.hpp"
#include "game/Player.hpp"
#include "game/GameEngine.hpp"
#include "common/Logger.hpp"
#include <algorithm>

Buff::Buff(const BuffConfig& config)
    : m_config(config), m_remainingTime(config.duration),
      m_tickTimer(0.0f), m_currentStacks(1), m_expired(false),
      m_applied(false), m_modifierId(0)
{
}

float Buff::GetRemainingTime() const
{
    return m_remainingTime;
}

void Buff::OnApply(std::shared_ptr<Player> target)
{
    if (m_applied)
        return;

    LOG_INFO("Buff ", m_config.id, " (", m_config.name, ") applied to player ", target->GetId());
    
    switch (m_config.type)
    {
    case BuffType::AttributeModifier:
    case BuffType::MovementSpeed:
        ApplyAttributeModifier(target);
        break;
    case BuffType::Stun:
        target->SetState(PlayerState::Online);
        target->SetMoving(false);
        break;
    default:
        break;
    }

    m_applied = true;
}

void Buff::OnUpdate(std::shared_ptr<Player> target, float deltaTime)
{
    if (m_expired)
        return;

    m_remainingTime -= deltaTime;
    
    if (m_remainingTime <= 0.0f)
    {
        m_expired = true;
        return;
    }

    if (m_config.type == BuffType::PeriodicDamage || 
        m_config.type == BuffType::PeriodicHeal)
    {
        m_tickTimer += deltaTime;
        if (m_tickTimer >= m_config.tickInterval)
        {
            m_tickTimer = 0.0f;
            ApplyPeriodicEffect(target);
        }
    }
}

void Buff::OnRemove(std::shared_ptr<Player> target)
{
    LOG_INFO("Buff ", m_config.id, " (", m_config.name, ") removed from player ", target->GetId());
    
    switch (m_config.type)
    {
    case BuffType::AttributeModifier:
    case BuffType::MovementSpeed:
        RemoveAttributeModifier(target);
        break;
    default:
        break;
    }

    m_applied = false;
}

void Buff::Refresh()
{
    m_remainingTime = m_config.duration;
    m_expired = false;
}

void Buff::Stack()
{
    if (m_config.stackType == BuffStackType::Stack)
    {
        m_currentStacks = std::min(m_currentStacks + 1, m_config.maxStacks);
        m_remainingTime = m_config.duration;
        m_expired = false;
    }
}

void Buff::ApplyAttributeModifier(std::shared_ptr<Player> target)
{
    if (m_modifierId != 0)
        return;

    auto& buffManager = BuffManager::Instance();
    
    uint64_t modifierId = 0;
    {
        static std::mutex s_mutex;
        std::lock_guard<std::mutex> lock(s_mutex);
        static uint64_t s_nextId = 1;
        modifierId = s_nextId++;
    }
    
    m_modifierId = modifierId;

    AttributeModifier modifier;
    modifier.id = modifierId;
    modifier.type = m_config.targetAttribute;
    modifier.modifierType = m_config.modifierType;
    modifier.value = m_config.value * static_cast<float>(m_currentStacks);
    modifier.priority = 10;

    target->GetAttributes().AddModifier(modifier);
}

void Buff::RemoveAttributeModifier(std::shared_ptr<Player> target)
{
    if (m_modifierId == 0)
        return;

    target->GetAttributes().RemoveModifier(m_modifierId);
    m_modifierId = 0;
}

void Buff::ApplyPeriodicEffect(std::shared_ptr<Player> target)
{
    float value = m_config.value * static_cast<float>(m_currentStacks);
    
    if (m_config.type == BuffType::PeriodicDamage)
    {
        target->GetAttributes().ModifyCurrentValue(AttributeType::CurrentHP, -value);
        LOG_INFO("Player ", target->GetId(), " takes ", value, " periodic damage");
    }
    else if (m_config.type == BuffType::PeriodicHeal)
    {
        target->GetAttributes().ModifyCurrentValue(AttributeType::CurrentHP, value);
        LOG_INFO("Player ", target->GetId(), " heals ", value, " HP");
    }

    float currentHP = target->GetAttributes().GetCurrent(AttributeType::CurrentHP);
    if (currentHP <= 0.0f)
    {
        target->SetState(PlayerState::Dead);
    }
}

BuffManager& BuffManager::Instance()
{
    static BuffManager instance;
    return instance;
}

void BuffManager::RegisterBuffTemplate(std::shared_ptr<Buff> buff)
{
    if (!buff)
        return;

    std::lock_guard<std::mutex> lock(m_mutex);
    m_buffTemplates[buff->GetId()] = buff;
}

void BuffManager::UnregisterBuffTemplate(BuffId buffId)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    m_buffTemplates.erase(buffId);
}

std::shared_ptr<Buff> BuffManager::GetBuffTemplate(BuffId buffId)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    auto it = m_buffTemplates.find(buffId);
    return (it != m_buffTemplates.end()) ? it->second : nullptr;
}

std::shared_ptr<Buff> BuffManager::CreateBuffTemplate(const BuffConfig& config)
{
    auto buff = std::make_shared<Buff>(config);
    RegisterBuffTemplate(buff);
    return buff;
}

std::shared_ptr<Buff> BuffManager::CloneBuff(BuffId buffId)
{
    auto templateBuff = GetBuffTemplate(buffId);
    if (!templateBuff)
        return nullptr;
    
    BuffConfig config;
    config.id = templateBuff->GetId();
    config.name = templateBuff->GetName();
    config.type = templateBuff->GetType();
    config.stackType = templateBuff->GetStackType();
    config.duration = templateBuff->GetTotalDuration();
    config.maxStacks = templateBuff->GetMaxStacks();
    
    return std::make_shared<Buff>(config);
}

void BuffManager::InitializeDefaultBuffs()
{
    BuffConfig config;
    
    config.id = 1;
    config.name = "AttackBuff";
    config.type = BuffType::AttributeModifier;
    config.stackType = BuffStackType::Refresh;
    config.duration = 10.0f;
    config.maxStacks = 1;
    config.value = 20.0f;
    config.targetAttribute = AttributeType::Attack;
    config.modifierType = ModifierType::Flat;
    CreateBuffTemplate(config);

    config.id = 2;
    config.name = "DefenseBuff";
    config.type = BuffType::AttributeModifier;
    config.stackType = BuffStackType::Refresh;
    config.duration = 10.0f;
    config.maxStacks = 1;
    config.value = 10.0f;
    config.targetAttribute = AttributeType::Defense;
    config.modifierType = ModifierType::Flat;
    CreateBuffTemplate(config);

    config.id = 3;
    config.name = "SpeedBuff";
    config.type = BuffType::MovementSpeed;
    config.stackType = BuffStackType::Refresh;
    config.duration = 5.0f;
    config.maxStacks = 1;
    config.value = 0.5f;
    config.targetAttribute = AttributeType::Speed;
    config.modifierType = ModifierType::Percent;
    CreateBuffTemplate(config);

    config.id = 4;
    config.name = "Poison";
    config.type = BuffType::PeriodicDamage;
    config.stackType = BuffStackType::Stack;
    config.duration = 8.0f;
    config.maxStacks = 5;
    config.value = 5.0f;
    config.tickInterval = 2.0f;
    CreateBuffTemplate(config);

    config.id = 5;
    config.name = "Regeneration";
    config.type = BuffType::PeriodicHeal;
    config.stackType = BuffStackType::Refresh;
    config.duration = 10.0f;
    config.maxStacks = 1;
    config.value = 10.0f;
    config.tickInterval = 2.0f;
    CreateBuffTemplate(config);

    LOG_INFO("Default buffs initialized");
}
