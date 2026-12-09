#pragma once

#include <map>
#include <string>
#include <vector>

#include <engine/Audio.h>

#include "../ui/Menu.h"
#include "SoundSettings.h"

// The game's sound effects, loaded from config/sounds.yaml and assets/sounds. Plays them by name.
class SoundBank
{
public:
    explicit SoundBank(engine::AudioManager& audio) : mAudio(audio) {}

    void load();

    // Picks up edits to the volumes without reloading the sounds
    void reloadSettings();

    void play(const std::string& name);
    void play(const std::vector<std::string>& names);

    // Whatever the player just did in a menu
    void playMenu(Menu& menu);

private:
    engine::AudioManager& mAudio;
    SoundSettings mSettings;
    std::map<std::string, double> mLastPlayed;
};
