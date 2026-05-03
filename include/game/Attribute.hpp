#pragma once

#include "common/Types.hpp"
#include "core/NonCopyable.hpp"
#include <unordered_map>
#include <mutex>

enum class ModifierType
{
    Flat,
    Percent
};

struct AttributeModifier
{
    uint64_t id;
    AttributeType type;
    ModifierType modifierType;
    float value;
    int32_t priority;

    AttributeModifier() 
        : id(0), type(AttributeType::MaxHP), 
          modifierType(ModifierType::Flat), value(0.0f), priority(0) {}

    AttributeModifier(uint64_t id_, AttributeType type_, 
                      ModifierType modType_, float value_, int32_t priority_ = 0)
        : id(id_), type(type_), modifierType(modType_), 
          value(value_), priority(priority_) {}

    bool operator<(const AttributeModifier& other) const
    {
        return priority < other.priority;
    }
};

class AttributeComponent : private NonCopyable
{
public:
    AttributeComponent();
    ~AttributeComponent() = default;

    void SetBase(AttributeType type, float value);
    float GetBase(AttributeType type) const;

    float GetCurrent(AttributeType type) const;
    float GetCurrentWithoutModifiers(AttributeType type) const;

    void AddModifier(const AttributeModifier& modifier);
    void RemoveModifier(uint64_t modifierId);
    void RemoveAllModifiers();
    bool HasModifier(uint64_t modifierId) const;

    void SetCurrentValue(AttributeType type, float value);
    void ModifyCurrentValue(AttributeType type, float delta);

    bool IsDirty() const { return m_dirty; }
    void ClearDirty() { m_dirty = false; }

private:
    void Recalculate(AttributeType type) const;

    mutable std::unordered_map<AttributeType, float> m_baseValues;
    mutable std::unordered_map<AttributeType, float> m_currentValues;
    mutable std::unordered_map<AttributeType, float> m_calculatedValues;
    
    std::unordered_map<AttributeType, std::vector<AttributeModifier>> m_modifiers;
    std::unordered_map<uint64_t, AttributeType> m_modifierToAttribute;
    
    mutable std::recursive_mutex m_mutex;
    mutable bool m_dirty = false;
};
