#pragma once

#include <map>
#include <string>

// How one sound effect plays; its wav in assets/sounds has the same name
struct SoundSetting
{
    float volume = 1.0f;
    float vary = 0.0f; // How far the pitch wanders each time, so repeats don't sound identical
};

struct SoundSettings
{
    float volume = 1.0f; // Over every effect
    std::map<std::string, SoundSetting> sounds;
};

// Returns an error, or nothing when it loaded
std::string loadSoundSettings(const std::string& path, SoundSettings& out);
