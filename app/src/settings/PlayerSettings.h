#pragma once

#include <string>

// What the player sets on the settings screen, kept between runs. Volumes go from 0 (silent) to MAX_VOLUME.
struct PlayerSettings
{
    static constexpr int MAX_VOLUME = 10;

    int master = MAX_VOLUME;
    int music = MAX_VOLUME;
    int effects = MAX_VOLUME;

    float masterLevel() const { return (float)master / MAX_VOLUME; }
    float musicLevel() const { return (float)music / MAX_VOLUME; }
    float effectsLevel() const { return (float)effects / MAX_VOLUME; }

    // "name = value" lines; anything unknown or out of range is ignored or clamped
    std::string toText() const;
    static PlayerSettings fromText(const std::string& text);

    // A file next to the game on desktop, the browser's local storage on the web
    static PlayerSettings load();
    void save() const;
};
