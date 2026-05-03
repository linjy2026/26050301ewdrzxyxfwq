#include "game/Attribute.hpp"
#include "common/Logger.hpp"
#include <algorithm>

AttributeComponent::AttributeComponent()
{
    m_baseValues[AttributeType::MaxHP] = 100.0f;
    m_baseValues[AttributeType::CurrentHP] = 100.0f;
    m_baseValues[AttributeType::MaxMP] = 100.0f;
    m_baseValues[AttributeType::CurrentMP] = 100.0f;
    m_baseValues[AttributeType::Attack] = 10.0f;
    m_baseValues[AttributeType::Defense] = 5.0f;
    m_baseValues[AttributeType::Speed] = DEFAULT_MOVE_SPEED;
    m_baseValues[AttributeType::CriticalRate] = 0.05f;
    m_baseValues[AttributeType::CriticalDamage] = 1.5f;

    m_calculatedValues = m_baseValues;
    m_currentValues[AttributeType::CurrentHP] = 100.0f;
    m_currentValues[AttributeType::CurrentMP] = 100.0f;
}

void AttributeComponent::SetBase(AttributeType type, float value)
{
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    m_baseValues[type] = value;
    m_dirty = true;
    Recalculate(type);
}

float AttributeComponent::GetBase(AttributeType type) const
{
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    auto it = m_baseValues.find(type);
    return (it != m_baseValues.end()) ? it->second : 0.0f;
}

float AttributeComponent::GetCurrent(AttributeType type) const
{
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    
    if (type == AttributeType::CurrentHP || type == AttributeType::CurrentMP)
    {
        auto it = m_currentValues.find(type);
        return (it != m_currentValues.end()) ? it->second : 0.0f;
    }
    
    Recalculate(type);
    auto it = m_calculatedValues.find(type);
    return (it != m_calculatedValues.end()) ? it->second : 0.0f;
}

float AttributeComponent::GetCurrentWithoutModifiers(AttributeType type) const
{
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    
    if (type == AttributeType::CurrentHP || type == AttributeType::CurrentMP)
    {
        auto it = m_currentValues.find(type);
        return (it != m_currentValues.end()) ? it->second : 0.0f;
    }
    
    auto it = m_baseValues.find(type);
    return (it != m_baseValues.end()) ? it->second : 0.0f;
}

void AttributeComponent::Recalculate(AttributeType type) const
{
    auto baseIt = m_baseValues.find(type);
    if (baseIt == m_baseValues.end())
        return;

    float baseValue = baseIt->second;
    float flatBonus = 0.0f;
    float percentBonus = 1.0f;

    auto modifiersIt = m_modifiers.find(type);
    if (modifiersIt != m_modifiers.end())
    {
        auto modifiers = modifiersIt->second;
        std::sort(modifiers.begin(), modifiers.end());

        for (const auto& mod : modifiers)
        {
            if (mod.modifierType == ModifierType::Flat)
            {
                flatBonus += mod.value;
            }
            else
            {
                percentBonus += mod.value;
            }
        }
    }

    m_calculatedValues[type] = (baseValue + flatBonus) * percentBonus;
}

void AttributeComponent::AddModifier(const AttributeModifier& modifier)
{
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    
    if (m_modifierToAttribute.count(modifier.id) > 0)
    {
        LOG_WARN("Modifier with id ", modifier.id, " already exists");
        return;
    }

    m_modifiers[modifier.type].push_back(modifier);
    m_modifierToAttribute[modifier.id] = modifier.type;
    m_dirty = true;
    Recalculate(modifier.type);
}

void AttributeComponent::RemoveModifier(uint64_t modifierId)
{
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    
    auto it = m_modifierToAttribute.find(modifierId);
    if (it == m_modifierToAttribute.end())
        return;

    AttributeType type = it->second;
    auto& modifiers = m_modifiers[type];
    
    for (auto modIt = modifiers.begin(); modIt != modifiers.end(); ++modIt)
    {
        if (modIt->id == modifierId)
        {
            modifiers.erase(modIt);
            break;
        }
    }

    m_modifierToAttribute.erase(it);
    m_dirty = true;
    Recalculate(type);
}

void AttributeComponent::RemoveAllModifiers()
{
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    m_modifiers.clear();
    m_modifierToAttribute.clear();
    m_calculatedValues = m_baseValues;
    m_dirty = true;
}

bool AttributeComponent::HasModifier(uint64_t modifierId) const
{
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    return m_modifierToAttribute.count(modifierId) > 0;
}

void AttributeComponent::SetCurrentValue(AttributeType type, float value)
{
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    
    if (type == AttributeType::CurrentHP)
    {
        float maxHP = GetCurrent(AttributeType::MaxHP);
        m_currentValues[type] = std::max(0.0f, std::min(value, maxHP));
        m_dirty = true;
    }
    else if (type == AttributeType::CurrentMP)
    {
        float maxMP = GetCurrent(AttributeType::MaxMP);
        m_currentValues[type] = std::max(0.0f, std::min(value, maxMP));
        m_dirty = true;
    }
}

void AttributeComponent::ModifyCurrentValue(AttributeType type, float delta)
{
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    
    if (type == AttributeType::CurrentHP)
    {
        float maxHP = GetCurrent(AttributeType::MaxHP);
        float current = m_currentValues[type] + delta;
        m_currentValues[type] = std::max(0.0f, std::min(current, maxHP));
        m_dirty = true;
    }
    else if (type == AttributeType::CurrentMP)
    {
        float maxMP = GetCurrent(AttributeType::MaxMP);
        float current = m_currentValues[type] + delta;
        m_currentValues[type] = std::max(0.0f, std::min(current, maxMP));
        m_dirty = true;
    }
}
