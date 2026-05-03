#include "storage/FileStorage.hpp"
#include "common/Logger.hpp"
#include <filesystem>
#include <iostream>

FileStorage& FileStorage::Instance()
{
    static FileStorage instance;
    return instance;
}

void FileStorage::SetSaveDirectory(const std::string& directory)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    m_saveDirectory = directory;
}

std::string FileStorage::GetPlayerFilePath(PlayerId playerId) const
{
    return m_saveDirectory + "/player_" + std::to_string(playerId) + ".dat";
}

void FileStorage::EnsureDirectoryExists() const
{
    namespace fs = std::filesystem;
    if (!fs::exists(m_saveDirectory))
    {
        fs::create_directories(m_saveDirectory);
    }
}

bool FileStorage::SerializePlayer(std::ofstream& stream, const PlayerSaveData& data)
{
    if (!stream.is_open())
        return false;

    stream.write(reinterpret_cast<const char*>(&data.playerId), sizeof(data.playerId));
    
    size_t nameLen = data.name.size();
    stream.write(reinterpret_cast<const char*>(&nameLen), sizeof(nameLen));
    stream.write(data.name.data(), nameLen);
    
    stream.write(reinterpret_cast<const char*>(&data.position.x), sizeof(data.position.x));
    stream.write(reinterpret_cast<const char*>(&data.position.y), sizeof(data.position.y));
    stream.write(reinterpret_cast<const char*>(&data.direction.x), sizeof(data.direction.x));
    stream.write(reinterpret_cast<const char*>(&data.direction.y), sizeof(data.direction.y));
    stream.write(reinterpret_cast<const char*>(&data.moveSpeed), sizeof(data.moveSpeed));
    
    stream.write(reinterpret_cast<const char*>(&data.maxHP), sizeof(data.maxHP));
    stream.write(reinterpret_cast<const char*>(&data.currentHP), sizeof(data.currentHP));
    stream.write(reinterpret_cast<const char*>(&data.maxMP), sizeof(data.maxMP));
    stream.write(reinterpret_cast<const char*>(&data.currentMP), sizeof(data.currentMP));
    stream.write(reinterpret_cast<const char*>(&data.attack), sizeof(data.attack));
    stream.write(reinterpret_cast<const char*>(&data.defense), sizeof(data.defense));
    stream.write(reinterpret_cast<const char*>(&data.speed), sizeof(data.speed));
    stream.write(reinterpret_cast<const char*>(&data.criticalRate), sizeof(data.criticalRate));
    stream.write(reinterpret_cast<const char*>(&data.criticalDamage), sizeof(data.criticalDamage));

    stream.flush();
    return true;
}

bool FileStorage::DeserializePlayer(std::ifstream& stream, PlayerSaveData& data)
{
    if (!stream.is_open())
        return false;

    stream.read(reinterpret_cast<char*>(&data.playerId), sizeof(data.playerId));
    if (stream.eof() || stream.fail())
        return false;

    size_t nameLen = 0;
    stream.read(reinterpret_cast<char*>(&nameLen), sizeof(nameLen));
    if (stream.eof() || stream.fail() || nameLen > 256)
        return false;

    data.name.resize(nameLen);
    stream.read(&data.name[0], nameLen);
    if (stream.eof() || stream.fail())
        return false;

    stream.read(reinterpret_cast<char*>(&data.position.x), sizeof(data.position.x));
    stream.read(reinterpret_cast<char*>(&data.position.y), sizeof(data.position.y));
    stream.read(reinterpret_cast<char*>(&data.direction.x), sizeof(data.direction.x));
    stream.read(reinterpret_cast<char*>(&data.direction.y), sizeof(data.direction.y));
    stream.read(reinterpret_cast<char*>(&data.moveSpeed), sizeof(data.moveSpeed));
    
    stream.read(reinterpret_cast<char*>(&data.maxHP), sizeof(data.maxHP));
    stream.read(reinterpret_cast<char*>(&data.currentHP), sizeof(data.currentHP));
    stream.read(reinterpret_cast<char*>(&data.maxMP), sizeof(data.maxMP));
    stream.read(reinterpret_cast<char*>(&data.currentMP), sizeof(data.currentMP));
    stream.read(reinterpret_cast<char*>(&data.attack), sizeof(data.attack));
    stream.read(reinterpret_cast<char*>(&data.defense), sizeof(data.defense));
    stream.read(reinterpret_cast<char*>(&data.speed), sizeof(data.speed));
    stream.read(reinterpret_cast<char*>(&data.criticalRate), sizeof(data.criticalRate));
    stream.read(reinterpret_cast<char*>(&data.criticalDamage), sizeof(data.criticalDamage));

    return !stream.fail();
}

bool FileStorage::SavePlayer(std::shared_ptr<Player> player)
{
    if (!player)
        return false;

    std::lock_guard<std::mutex> lock(m_mutex);
    EnsureDirectoryExists();

    PlayerSaveData data;
    data.playerId = player->GetId();
    data.name = player->GetName();
    data.position = player->GetPosition();
    data.direction = player->GetDirection();
    data.moveSpeed = player->GetMoveSpeed();
    
    const auto& attrs = player->GetAttributes();
    data.maxHP = attrs.GetCurrent(AttributeType::MaxHP);
    data.currentHP = attrs.GetCurrent(AttributeType::CurrentHP);
    data.maxMP = attrs.GetCurrent(AttributeType::MaxMP);
    data.currentMP = attrs.GetCurrent(AttributeType::CurrentMP);
    data.attack = attrs.GetCurrent(AttributeType::Attack);
    data.defense = attrs.GetCurrent(AttributeType::Defense);
    data.speed = attrs.GetCurrent(AttributeType::Speed);
    data.criticalRate = attrs.GetCurrent(AttributeType::CriticalRate);
    data.criticalDamage = attrs.GetCurrent(AttributeType::CriticalDamage);

    std::string filePath = GetPlayerFilePath(player->GetId());
    std::ofstream file(filePath, std::ios::binary | std::ios::trunc);
    
    if (!file.is_open())
    {
        LOG_ERROR("Failed to open save file: ", filePath);
        return false;
    }

    bool result = SerializePlayer(file, data);
    file.close();

    if (result)
    {
        m_cache[player->GetId()] = data;
        LOG_INFO("Saved player ", player->GetId(), " to ", filePath);
    }
    else
    {
        LOG_ERROR("Failed to serialize player ", player->GetId());
    }

    return result;
}

std::shared_ptr<Player> FileStorage::LoadPlayer(PlayerId playerId)
{
    std::lock_guard<std::mutex> lock(m_mutex);

    PlayerSaveData data;
    bool fromCache = false;

    auto cacheIt = m_cache.find(playerId);
    if (cacheIt != m_cache.end())
    {
        data = cacheIt->second;
        fromCache = true;
    }
    else
    {
        std::string filePath = GetPlayerFilePath(playerId);
        std::ifstream file(filePath, std::ios::binary);
        
        if (!file.is_open())
        {
            LOG_WARN("Player save file not found: ", filePath);
            return nullptr;
        }

        if (!DeserializePlayer(file, data))
        {
            LOG_ERROR("Failed to deserialize player from ", filePath);
            file.close();
            return nullptr;
        }
        file.close();
    }

    if (data.playerId != playerId)
    {
        LOG_ERROR("Player ID mismatch in save file");
        return nullptr;
    }

    auto player = std::make_shared<Player>(playerId);
    player->SetName(data.name);
    player->SetPosition(data.position);
    player->SetDirection(data.direction);
    player->SetMoveSpeed(data.moveSpeed);

    auto& attrs = player->GetAttributes();
    attrs.SetBase(AttributeType::MaxHP, data.maxHP);
    attrs.SetCurrentValue(AttributeType::CurrentHP, data.currentHP);
    attrs.SetBase(AttributeType::MaxMP, data.maxMP);
    attrs.SetCurrentValue(AttributeType::CurrentMP, data.currentMP);
    attrs.SetBase(AttributeType::Attack, data.attack);
    attrs.SetBase(AttributeType::Defense, data.defense);
    attrs.SetBase(AttributeType::Speed, data.speed);
    attrs.SetBase(AttributeType::CriticalRate, data.criticalRate);
    attrs.SetBase(AttributeType::CriticalDamage, data.criticalDamage);

    if (!fromCache)
    {
        m_cache[playerId] = data;
    }

    LOG_INFO("Loaded player ", playerId, " successfully");
    return player;
}

bool FileStorage::PlayerExists(PlayerId playerId) const
{
    std::lock_guard<std::mutex> lock(m_mutex);
    
    if (m_cache.count(playerId) > 0)
        return true;

    namespace fs = std::filesystem;
    std::string filePath = GetPlayerFilePath(playerId);
    return fs::exists(filePath);
}

void FileStorage::DeletePlayer(PlayerId playerId)
{
    std::lock_guard<std::mutex> lock(m_mutex);

    m_cache.erase(playerId);

    namespace fs = std::filesystem;
    std::string filePath = GetPlayerFilePath(playerId);
    if (fs::exists(filePath))
    {
        fs::remove(filePath);
        LOG_INFO("Deleted player save: ", filePath);
    }
}

bool FileStorage::SaveAllPlayers()
{
    LOG_INFO("Saving all players...");
    return true;
}

void FileStorage::LoadAllPlayers()
{
    std::lock_guard<std::mutex> lock(m_mutex);

    namespace fs = std::filesystem;
    if (!fs::exists(m_saveDirectory))
        return;

    for (const auto& entry : fs::directory_iterator(m_saveDirectory))
    {
        if (!entry.is_regular_file())
            continue;

        std::string filename = entry.path().filename().string();
        if (filename.substr(0, 7) != "player_" || filename.substr(filename.size() - 4) != ".dat")
            continue;

        std::string idStr = filename.substr(7, filename.size() - 11);
        try
        {
            PlayerId playerId = std::stoull(idStr);
            
            std::ifstream file(entry.path().string(), std::ios::binary);
            if (file.is_open())
            {
                PlayerSaveData data;
                if (DeserializePlayer(file, data))
                {
                    m_cache[playerId] = data;
                }
                file.close();
            }
        }
        catch (...)
        {
            continue;
        }
    }

    LOG_INFO("Loaded ", m_cache.size(), " players from cache");
}

std::vector<PlayerId> FileStorage::GetAllPlayerIds() const
{
    std::lock_guard<std::mutex> lock(m_mutex);
    
    std::vector<PlayerId> ids;
    ids.reserve(m_cache.size());
    
    for (const auto& pair : m_cache)
    {
        ids.push_back(pair.first);
    }
    
    return ids;
}

size_t FileStorage::GetPlayerCount() const
{
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_cache.size();
}
