#pragma once
#include<string>
#include<map>
#include<mutex>


class Config{
    public:
        static Config& getInstance(){
            static Config instance;
            return instance;
        }

        bool loadConfig(const std::string& filePath);
        bool reloadConfig();

        std::string getString(const std::string& section,const std::string& key,const std::string& defaultValue="");
        int getInt(const std::string& section,const std::string& key, int defaultValue=0);
        bool getBool(const std::string& section,const std::string& key, bool defaultValue=false);

    private:
        Config()=default;
        void trim(std::string& str);
        std::string m_filePath;
        std::map<std::string,map<std::string,std::string>>m_configData;
        std::mutex m_mutex;
}