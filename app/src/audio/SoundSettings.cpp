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
        for (const auto& entry : root["sounds"])
        {
            std::string name = entry.first.as<std::string>();
            SoundSetting setting;
            setting.volume = entry.second["volume"].as<float>(1.0f);
            setting.vary = entry.second["vary"].as<float>(0.0f);
            if (setting.volume < 0.0f || setting.volume > 2.0f || setting.vary < 0.0f || setting.vary > 0.5f)
            {
                throw std::runtime_error(name + ": volume must be 0 to 2 and vary 0 to 0.5");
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
