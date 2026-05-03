#pragma once

#include "core/NonCopyable.hpp"
#include "common/Types.hpp"
#include <unordered_map>
#include <string>

class Config : private NonCopyable
{
public:
    static Config& Instance();

    bool Load(const std::string& filename);
    bool GetInt(const std::string& key, int& value) const;
    bool GetString(const std::string& key, std::string& value) const;
    bool GetFloat(const std::string& key, float& value) const;
    bool GetBool(const std::string& key, bool& value) const;

private:
    Config() = default;
    ~Config() = default;

    void ParseLine(const std::string& line);
    std::string Trim(const std::string& str);

    std::unordered_map<std::string, std::string> m_settings;
};
