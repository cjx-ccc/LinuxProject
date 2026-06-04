#include "Config.h"
#include <fstream>
#include <sstream>
#include <algorithm>
#include <cctype>
#include <stdexcept>

void Config::trim(std::string& str)
{
    str.erase(str.begin(), std::find_if(str.begin(), str.end(), [](unsigned char c) {
        return !std::isspace(static_cast<int>(c));
    }));
    str.erase(std::find_if(str.rbegin(), str.rend(), [](unsigned char c) {
        return !std::isspace(static_cast<int>(c));
    }).base(), str.end());
}

bool Config::loadConfig(const std::string& filePath)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    m_filePath = filePath;
    std::ifstream file(filePath);
    if(!file.is_open()) return false;

    m_configData.clear();
    std::string line, currentSection;
    while(std::getline(file, line))
    {
        trim(line);
        if(line.empty() || line[0] == '#' || line[0] == ';') continue;

        // 节解析
        if(line[0] == '[' && line.back() == ']')
        {
            currentSection = line.substr(1, line.size()-2);
            trim(currentSection);
            continue;
        }

        // 键值对解析
        size_t eqPos = line.find('=');
        if(eqPos == std::string::npos) continue;

        std::string key = line.substr(0, eqPos);
        std::string value = line.substr(eqPos+1);
        trim(key);
        trim(value);

        if(!currentSection.empty())
        {
            m_configData[currentSection][key] = value;
        }
    }

    file.close();
    return true;
}

bool Config::reloadConfig()
{
    return loadConfig(m_filePath);
}

std::string Config::getString(const std::string& section, const std::string& key, const std::string& defaultValue)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    auto itSection = m_configData.find(section);
    if(itSection == m_configData.end()) return defaultValue;

    auto itKey = itSection->second.find(key);
    if(itKey == itSection->second.end()) return defaultValue;

    return itKey->second;
}

int Config::getInt(const std::string& section, const std::string& key, int defaultValue)
{
    std::string val = getString(section, key, "");
    if(val.empty()) return defaultValue;
    try
    {
        size_t idx = 0;
        int v = std::stoi(val, &idx);
        if(idx != val.size()) return defaultValue;
        return v;
    }
    catch(const std::exception&)
    {
        return defaultValue;
    }
}

bool Config::getBool(const std::string& section, const std::string& key, bool defaultValue)
{
    std::string val = getString(section, key, "");
    if(val == "true" || val == "1" || val == "yes") return true;
    if(val == "false" || val == "0" || val == "no") return false;
    return defaultValue;
}