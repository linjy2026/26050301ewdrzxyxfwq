#include "common/Config.hpp"
#include "common/Logger.hpp"
#include <fstream>
#include <sstream>
#include <algorithm>

Config& Config::Instance()
{
    static Config instance;
    return instance;
}

bool Config::Load(const std::string& filename)
{
    std::ifstream file(filename);
    if (!file.is_open())
    {
        LOG_ERROR("Failed to open config file: ", filename);
        return false;
    }

    std::string line;
    while (std::getline(file, line))
    {
        ParseLine(line);
    }

    file.close();
    return true;
}

void Config::ParseLine(const std::string& line)
{
    if (line.empty() || line[0] == '#' || line[0] == ';')
        return;

    size_t eqPos = line.find('=');
    if (eqPos == std::string::npos)
        return;

    std::string key = Trim(line.substr(0, eqPos));
    std::string value = Trim(line.substr(eqPos + 1));

    if (!key.empty())
        m_settings[key] = value;
}

std::string Config::Trim(const std::string& str)
{
    size_t first = str.find_first_not_of(" \t");
    if (first == std::string::npos)
        return "";

    size_t last = str.find_last_not_of(" \t");
    return str.substr(first, last - first + 1);
}

bool Config::GetInt(const std::string& key, int& value) const
{
    auto it = m_settings.find(key);
    if (it == m_settings.end())
        return false;

    try
    {
        value = std::stoi(it->second);
        return true;
    }
    catch (...)
    {
        return false;
    }
}

bool Config::GetString(const std::string& key, std::string& value) const
{
    auto it = m_settings.find(key);
    if (it == m_settings.end())
        return false;

    value = it->second;
    return true;
}

bool Config::GetFloat(const std::string& key, float& value) const
{
    auto it = m_settings.find(key);
    if (it == m_settings.end())
        return false;

    try
    {
        value = std::stof(it->second);
        return true;
    }
    catch (...)
    {
        return false;
    }
}

bool Config::GetBool(const std::string& key, bool& value) const
{
    auto it = m_settings.find(key);
    if (it == m_settings.end())
        return false;

    std::string val = it->second;
    std::transform(val.begin(), val.end(), val.begin(), ::tolower);

    value = (val == "true" || val == "1" || val == "yes");
    return true;
}
