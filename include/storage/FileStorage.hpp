#pragma once

#include "common/Types.hpp"
#include "game/Player.hpp"
#include "core/NonCopyable.hpp"
#include <memory>
#include <string>
#include <unordered_map>
#include <mutex>
#include <fstream>

struct PlayerSaveData
{
    PlayerId playerId;
    std::string name;
    Vector2 position;
    Vector2 direction;
    float moveSpeed;
    
    float maxHP;
    float currentHP;
    float maxMP;
    float currentMP;
    float attack;
    float defense;
    float speed;
    float criticalRate;
    float criticalDamage;

    PlayerSaveData()
        : playerId(INVALID_PLAYER_ID), moveSpeed(DEFAULT_MOVE_SPEED),
          maxHP(100.0f), currentHP(100.0f), maxMP(100.0f), currentMP(100.0f),
          attack(10.0f), defense(5.0f), speed(DEFAULT_MOVE_SPEED),
          criticalRate(0.05f), criticalDamage(1.5f) {}
};

class FileStorage : private NonCopyable
{
public:
    static FileStorage& Instance();

    void SetSaveDirectory(const std::string& directory);
    const std::string& GetSaveDirectory() const { return m_saveDirectory; }

    bool SavePlayer(std::shared_ptr<Player> player);
    std::shared_ptr<Player> LoadPlayer(PlayerId playerId);
    
    bool PlayerExists(PlayerId playerId) const;
    void DeletePlayer(PlayerId playerId);

    bool SaveAllPlayers();
    void LoadAllPlayers();

    std::vector<PlayerId> GetAllPlayerIds() const;
    size_t GetPlayerCount() const;

private:
    FileStorage() = default;
    ~FileStorage() = default;

    std::string GetPlayerFilePath(PlayerId playerId) const;
    void EnsureDirectoryExists() const;

    bool SerializePlayer(std::ofstream& stream, const PlayerSaveData& data);
    bool DeserializePlayer(std::ifstream& stream, PlayerSaveData& data);

    std::string m_saveDirectory = "saves";
    mutable std::mutex m_mutex;
    
    std::unordered_map<PlayerId, PlayerSaveData> m_cache;
};
