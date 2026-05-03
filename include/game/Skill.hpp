#pragma once

#include "common/Types.hpp"
#include "core/NonCopyable.hpp"
#include <memory>
#include <string>
#include <unordered_map>
#include <mutex>
#include <vector>
#include <functional>

class Player;
class Scene;

enum class SkillTargetType
{
    None,
    Single,
    Area,
    Self,
    Direction
};

enum class SkillDamageType
{
    Physical,
    Magical,
    True
};

struct SkillConfig
{
    SkillId id;
    std::string name;
    SkillTargetType targetType;
    SkillDamageType damageType;
    float damage;
    float range;
    float cooldown;
    float castTime;
    float mpCost;
    float areaRadius;
    BuffId applyBuffId;
    BuffId selfBuffId;
    bool canCastWhileMoving;
    bool canCastWhileStunned;
    bool interruptOnMove;

    SkillConfig()
        : id(INVALID_SKILL_ID), targetType(SkillTargetType::None),
          damageType(SkillDamageType::Physical), damage(0.0f),
          range(0.0f), cooldown(0.0f), castTime(0.0f),
          mpCost(0.0f), areaRadius(0.0f),
          applyBuffId(INVALID_BUFF_ID), selfBuffId(INVALID_BUFF_ID),
          canCastWhileMoving(false), canCastWhileStunned(false),
          interruptOnMove(true) {}
};

struct SkillCastInfo
{
    SkillId skillId;
    PlayerId casterId;
    PlayerId targetId;
    Vector2 targetPosition;
    Vector2 direction;
    float castProgress;
    bool isCasting;
    std::chrono::steady_clock::time_point startTime;
};

using SkillEffect = std::function<void(std::shared_ptr<Scene>, 
                                        std::shared_ptr<Player>, const SkillCastInfo&)>;

class Skill : public std::enable_shared_from_this<Skill>, private NonCopyable
{
public:
    explicit Skill(SkillId id, const std::string& name = "");
    ~Skill() = default;

    SkillId GetId() const { return m_config.id; }
    const std::string& GetName() const { return m_config.name; }
    
    float GetDamage() const { return m_config.damage; }
    float GetRange() const { return m_config.range; }
    float GetCooldown() const { return m_config.cooldown; }
    float GetCastTime() const { return m_config.castTime; }
    float GetMPCost() const { return m_config.mpCost; }
    
    SkillTargetType GetTargetType() const { return m_config.targetType; }
    SkillDamageType GetDamageType() const { return m_config.damageType; }

    void SetDamage(float damage) { m_config.damage = damage; }
    void SetRange(float range) { m_config.range = range; }
    void SetCooldown(float cooldown) { m_config.cooldown = cooldown; }
    void SetCastTime(float castTime) { m_config.castTime = castTime; }
    void SetMPCost(float mpCost) { m_config.mpCost = mpCost; }
    void SetTargetType(SkillTargetType type) { m_config.targetType = type; }
    void SetDamageType(SkillDamageType type) { m_config.damageType = type; }
    void SetConfig(const SkillConfig& config) { m_config = config; }

    void AddEffect(SkillEffect effect);
    void Execute(std::shared_ptr<Scene> scene, std::shared_ptr<Player> caster, 
                 const SkillCastInfo& info) const;

    bool CanCast(std::shared_ptr<Player> caster) const;

private:
    SkillConfig m_config;
    std::vector<SkillEffect> m_effects;
};

class SkillManager : private NonCopyable
{
public:
    static SkillManager& Instance();

    void RegisterSkill(std::shared_ptr<Skill> skill);
    void UnregisterSkill(SkillId skillId);
    std::shared_ptr<Skill> GetSkill(SkillId skillId);
    
    std::shared_ptr<Skill> CreateSkill(const SkillConfig& config);
    void InitializeDefaultSkills();

private:
    SkillManager() = default;
    ~SkillManager() = default;

    mutable std::mutex m_mutex;
    std::unordered_map<SkillId, std::shared_ptr<Skill>> m_skills;
};
