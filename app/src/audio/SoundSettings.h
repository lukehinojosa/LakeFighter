#pragma once

#include <map>
#include <string>

// How one sound effect plays; its wav in assets/sounds has the same name
struct SoundSetting
{
    float volume = 1.0f;
    float vary = 0.0f; // How far the pitch wanders each time, so repeats don't sound identical
    float duck = 0.0f; // Seconds the music stays quiet under it
};

struct MusicSetting
{
    float volume = 1.0f;
    float loopFrom = 0.0f; // Seconds in; what comes before plays only once
};

struct SoundSettings
{
    float volume = 1.0f; // Over every effect
    std::map<std::string, SoundSetting> sounds;
    std::map<std::string, MusicSetting> music; // Each track in assets/music
    std::string background; // The track that plays by default
    std::string battle; // The track for rivals and the boss
    std::string ending; // The track for beating the last boss
    float duckedMusic = 1.0f; // How loud music stays under a jingle
};

// Returns an error, or nothing when it loaded
std::string loadSoundSettings(const std::string& path, SoundSettings& out);
