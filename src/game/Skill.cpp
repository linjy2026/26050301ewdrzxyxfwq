#include "game/Skill.hpp"
#include "game/Player.hpp"
#include "game/Scene.hpp"
#include "game/Buff.hpp"
#include "game/GameEngine.hpp"
#include "common/Logger.hpp"
#include <cmath>

Skill::Skill(SkillId id, const std::string& name)
{
    m_config.id = id;
    m_config.name = name;
}

void Skill::AddEffect(SkillEffect effect)
{
    if (effect)
    {
        m_effects.push_back(effect);
    }
}

void Skill::Execute(std::shared_ptr<Scene> scene, std::shared_ptr<Player> caster,
                    const SkillCastInfo& info) const
{
    if (!scene || !caster)
        return;

    LOG_INFO("Player ", caster->GetId(), " casts skill ", m_config.id, " (", m_config.name, ")");

    for (const auto& effect : m_effects)
    {
        try
        {
            effect(scene, caster, info);
        }
        catch (const std::exception& e)
        {
            LOG_ERROR("Skill effect exception: ", e.what());
        }
    }

    if (m_config.selfBuffId != INVALID_BUFF_ID)
    {
        auto buff = BuffManager::Instance().CloneBuff(m_config.selfBuffId);
        if (buff)
        {
            caster->AddBuff(buff);
        }
    }
}

bool Skill::CanCast(std::shared_ptr<Player> caster) const
{
    if (!caster)
        return false;

    if (caster->GetState() == PlayerState::Dead)
        return false;

    if (caster->IsMoving() && !m_config.canCastWhileMoving)
        return false;

    if (caster->GetState() == PlayerState::Attacking)
        return false;

    float currentMP = caster->GetAttributes().GetCurrent(AttributeType::CurrentMP);
    if (currentMP < m_config.mpCost)
        return false;

    return true;
}

SkillManager& SkillManager::Instance()
{
    static SkillManager instance;
    return instance;
}

void SkillManager::RegisterSkill(std::shared_ptr<Skill> skill)
{
    if (!skill)
        return;

    std::lock_guard<std::mutex> lock(m_mutex);
    m_skills[skill->GetId()] = skill;
}

void SkillManager::UnregisterSkill(SkillId skillId)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    m_skills.erase(skillId);
}

std::shared_ptr<Skill> SkillManager::GetSkill(SkillId skillId)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    auto it = m_skills.find(skillId);
    return (it != m_skills.end()) ? it->second : nullptr;
}

std::shared_ptr<Skill> SkillManager::CreateSkill(const SkillConfig& config)
{
    auto skill = std::make_shared<Skill>(config.id, config.name);
    skill->SetConfig(config);

    skill->AddEffect([config](std::shared_ptr<Scene> scene, 
                                std::shared_ptr<Player> caster,
                                const SkillCastInfo& info)
    {
        if (!scene || !caster)
            return;

        std::vector<PlayerId> targetIds;
        
        if (config.targetType == SkillTargetType::Single && info.targetId != INVALID_PLAYER_ID)
        {
            targetIds.push_back(info.targetId);
        }
        else if (config.targetType == SkillTargetType::Area)
        {
            targetIds = scene->GetPlayersInRange(info.targetPosition, config.areaRadius);
        }
        else if (config.targetType == SkillTargetType::Self)
        {
            targetIds.push_back(caster->GetId());
        }

        float casterAttack = caster->GetAttributes().GetCurrent(AttributeType::Attack);
        float baseDamage = config.damage + casterAttack * 0.5f;
        
        float criticalChance = caster->GetAttributes().GetCurrent(AttributeType::CriticalRate);
        float criticalMultiplier = caster->GetAttributes().GetCurrent(AttributeType::CriticalDamage);

        for (PlayerId targetId : targetIds)
        {
            if (targetId == caster->GetId() && config.targetType != SkillTargetType::Self)
                continue;

            auto target = scene->GetPlayer(targetId);
            if (!target)
                continue;

            float distance = caster->GetPosition().Distance(target->GetPosition());
            if (distance > config.range)
                continue;

            bool isCritical = (static_cast<float>(rand()) / RAND_MAX) < criticalChance;
            float finalDamage = isCritical ? baseDamage * criticalMultiplier : baseDamage;
            
            float targetDefense = target->GetAttributes().GetCurrent(AttributeType::Defense);
            float actualDamage = std::max(1.0f, finalDamage - targetDefense * 0.3f);

            target->GetAttributes().ModifyCurrentValue(AttributeType::CurrentHP, -actualDamage);
            
            LOG_INFO("Skill hits ", targetId, " for ", actualDamage, " damage");

            if (config.applyBuffId != INVALID_BUFF_ID)
            {
                auto buff = BuffManager::Instance().CloneBuff(config.applyBuffId);
                if (buff)
                {
                    target->AddBuff(buff);
                }
            }

            Packet hitPacket(PacketType::SkillHit);
            hitPacket << caster->GetId() << targetId << config.id << actualDamage 
                       << static_cast<uint8_t>(isCritical ? 1 : 0);
            
            auto neighbors = scene->GetNearbyPlayers(targetId);
            for (PlayerId neighborId : neighbors)
            {
                GameEngine::Instance().SendToPlayer(neighborId, hitPacket);
            }
            GameEngine::Instance().SendToPlayer(targetId, hitPacket);

            float currentHP = target->GetAttributes().GetCurrent(AttributeType::CurrentHP);
            if (currentHP <= 0.0f)
            {
                target->SetState(PlayerState::Dead);
                LOG_INFO("Player ", targetId, " killed by skill");
            }
        }
    });

    RegisterSkill(skill);
    return skill;
}

void SkillManager::InitializeDefaultSkills()
{
    SkillConfig config;

    config.id = 1;
    config.name = "BasicAttack";
    config.targetType = SkillTargetType::Single;
    config.damageType = SkillDamageType::Physical;
    config.damage = 15.0f;
    config.range = 30.0f;
    config.cooldown = 1.0f;
    config.castTime = 0.0f;
    config.mpCost = 0.0f;
    config.canCastWhileMoving = true;
    CreateSkill(config);

    config.id = 2;
    config.name = "Fireball";
    config.targetType = SkillTargetType::Area;
    config.damageType = SkillDamageType::Magical;
    config.damage = 30.0f;
    config.range = 50.0f;
    config.areaRadius = 8.0f;
    config.cooldown = 3.0f;
    config.castTime = 1.0f;
    config.mpCost = 20.0f;
    config.applyBuffId = 4;
    CreateSkill(config);

    config.id = 3;
    config.name = "Heal";
    config.targetType = SkillTargetType::Self;
    config.damageType = SkillDamageType::Physical;
    config.damage = -50.0f;
    config.range = 0.0f;
    config.cooldown = 5.0f;
    config.castTime = 1.5f;
    config.mpCost = 30.0f;
    config.selfBuffId = 5;
    CreateSkill(config);

    config.id = 4;
    config.name = "PowerStrike";
    config.targetType = SkillTargetType::Single;
    config.damageType = SkillDamageType::Physical;
    config.damage = 40.0f;
    config.range = 25.0f;
    config.cooldown = 4.0f;
    config.castTime = 0.5f;
    config.mpCost = 15.0f;
    config.selfBuffId = 1;
    CreateSkill(config);

    config.id = 5;
    config.name = "Dash";
    config.targetType = SkillTargetType::Self;
    config.damageType = SkillDamageType::Physical;
    config.damage = 0.0f;
    config.range = 0.0f;
    config.cooldown = 8.0f;
    config.castTime = 0.0f;
    config.mpCost = 10.0f;
    config.selfBuffId = 3;
    config.canCastWhileMoving = true;
    CreateSkill(config);

    LOG_INFO("Default skills initialized");
}
