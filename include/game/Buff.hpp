#pragma once

#include "common/Types.hpp"
#include "game/Attribute.hpp"
#include "core/NonCopyable.hpp"
#include <memory>
#include <string>
#include <unordered_map>
#include <mutex>
#include <chrono>

class Player;

enum class BuffType
{
    AttributeModifier,
    PeriodicDamage,
    PeriodicHeal,
    Stun,
    Immunity,
    MovementSpeed
};

enum class BuffStackType
{
    None,
    Refresh,
    Stack,
    Replace
};

struct BuffConfig
{
    BuffId id;
    std::string name;
    BuffType type;
    BuffStackType stackType;
    float duration;
    int32_t maxStacks;
    float value;
    float tickInterval;
    AttributeType targetAttribute;
    ModifierType modifierType;

    BuffConfig()
        : id(INVALID_BUFF_ID), type(BuffType::AttributeModifier),
          stackType(BuffStackType::Refresh), duration(0.0f),
          maxStacks(1), value(0.0f), tickInterval(0.0f),
          targetAttribute(AttributeType::MaxHP), modifierType(ModifierType::Flat) {}
};

class Buff : public std::enable_shared_from_this<Buff>, private NonCopyable
{
public:
    explicit Buff(const BuffConfig& config);
    ~Buff() = default;

    BuffId GetId() const { return m_config.id; }
    const std::string& GetName() const { return m_config.name; }
    BuffType GetType() const { return m_config.type; }
    BuffStackType GetStackType() const { return m_config.stackType; }

    float GetRemainingTime() const;
    float GetTotalDuration() const { return m_config.duration; }
    int32_t GetCurrentStacks() const { return m_currentStacks; }
    int32_t GetMaxStacks() const { return m_config.maxStacks; }

    void OnApply(std::shared_ptr<Player> target);
    void OnUpdate(std::shared_ptr<Player> target, float deltaTime);
    void OnRemove(std::shared_ptr<Player> target);

    bool IsExpired() const { return m_expired; }
    void SetExpired(bool expired) { m_expired = expired; }

    void Refresh();
    void Stack();

    uint64_t GetModifierId() const { return m_modifierId; }

private:
    void ApplyAttributeModifier(std::shared_ptr<Player> target);
    void RemoveAttributeModifier(std::shared_ptr<Player> target);
    void ApplyPeriodicEffect(std::shared_ptr<Player> target);

    BuffConfig m_config;
    float m_remainingTime;
    float m_tickTimer;
    int32_t m_currentStacks;
    bool m_expired;
    bool m_applied;
    uint64_t m_modifierId;
};

struct ActiveBuff
{
    BuffId buffId;
    float remainingTime;
    float tickTimer;
    int32_t currentStacks;
    uint64_t modifierId;
    bool isApplied;

    ActiveBuff() 
        : buffId(INVALID_BUFF_ID), remainingTime(0.0f), 
          tickTimer(0.0f), currentStacks(1), 
          modifierId(0), isApplied(false) {}

    explicit ActiveBuff(BuffId id, float duration, int32_t stacks = 1)
        : buffId(id), remainingTime(duration), 
          tickTimer(0.0f), currentStacks(stacks),
          modifierId(0), isApplied(false) {}
};

class BuffManager : private NonCopyable
{
public:
    static BuffManager& Instance();

    void RegisterBuffTemplate(std::shared_ptr<Buff> buff);
    void UnregisterBuffTemplate(BuffId buffId);
    std::shared_ptr<Buff> GetBuffTemplate(BuffId buffId);
    
    std::shared_ptr<Buff> CreateBuffTemplate(const BuffConfig& config);
    std::shared_ptr<Buff> CloneBuff(BuffId buffId);
    void InitializeDefaultBuffs();

private:
    BuffManager() = default;
    ~BuffManager() = default;

    mutable std::mutex m_mutex;
    std::unordered_map<BuffId, std::shared_ptr<Buff>> m_buffTemplates;
};
