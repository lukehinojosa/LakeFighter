#include "SoundSettings.h"

#include <exception>
#include <stdexcept>

#include <yaml-cpp/yaml.h>

std::string loadSoundSettings(const std::string& path, SoundSettings& out)
{
    try
    {
        YAML::Node root = YAML::LoadFile(path);
        SoundSettings loaded;
        loaded.volume = root["volume"].as<float>(1.0f);
        loaded.duckedMusic = root["ducked_music"].as<float>(1.0f);
        if (loaded.duckedMusic < 0.0f || loaded.duckedMusic > 1.0f)
        {
            throw std::runtime_error("ducked_music must be 0 to 1");
        }
        for (const auto& entry : root["music"])
        {
            std::string name = entry.first.as<std::string>();
            MusicSetting setting;
            setting.volume = entry.second["volume"].as<float>(1.0f);
            setting.loopFrom = entry.second["loop_from"].as<float>(0.0f);
            if (setting.volume < 0.0f || setting.volume > 2.0f || setting.loopFrom < 0.0f)
            {
                throw std::runtime_error(name + ": music volume must be 0 to 2 and loop_from 0 or more");
            }
            loaded.music[name] = setting;
        }
        loaded.background = root["background"].as<std::string>("");
        loaded.battle = root["battle"].as<std::string>("");
        loaded.ending = root["ending"].as<std::string>("");
        for (const std::string& name : { loaded.background, loaded.battle, loaded.ending })
        {
            if (!name.empty() && loaded.music.count(name) == 0)
            {
                throw std::runtime_error("no music called " + name);
            }
        }
        for (const auto& entry : root["sounds"])
        {
            std::string name = entry.first.as<std::string>();
            SoundSetting setting;
            setting.volume = entry.second["volume"].as<float>(1.0f);
            setting.vary = entry.second["vary"].as<float>(0.0f);
            setting.duck = entry.second["duck"].as<float>(0.0f);
            if (setting.volume < 0.0f || setting.volume > 2.0f || setting.vary < 0.0f || setting.vary > 0.5f || setting.duck < 0.0f)
            {
                throw std::runtime_error(name + ": volume must be 0 to 2, vary 0 to 0.5 and duck 0 or more");
            }
            loaded.sounds[name] = setting;
        }
        out = loaded;
        return "";
    }
    catch (const std::exception& e)
    {
        return path + ": " + e.what();
    }
}
