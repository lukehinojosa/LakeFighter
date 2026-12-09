#pragma once

#include <map>
#include <string>
#include <vector>

#include <engine/Audio.h>

#include "../ui/Menu.h"
#include "MusicFade.h"
#include "SoundCues.h"
#include "SoundSettings.h"

// The game's sound effects and music, set up by config/sounds.yaml. Plays them by name.
class SoundBank
{
public:
    explicit SoundBank(engine::AudioManager& audio) : mAudio(audio) {}

    void load();

    // Picks up edits to the volumes and choice of music without reloading the sounds
    void reloadSettings();

    void play(const std::string& name);
    void play(const std::vector<std::string>& names);

    // Whatever the player just did in a menu
    void playMenu(Menu& menu);

    // Fades to a track, or cuts to it, which loops until another takes over. Asking for the one already playing lets it carry on.
    void playMusic(const std::string& name, bool cut = false);
    void playBackground();

    // Whichever suits, with the battle's cutting straight in
    void playMusicFor(MusicMood mood);

    // Seconds into the ending's music, or below 0 when something else is playing
    float getEndingSeconds() const;
    float getBackgroundSeconds() const; // Same, for the background music

    // The player's own levels from 0 to 1, on top of the mix in sounds.yaml
    void setVolumes(float master, float music, float effects);

    // Call every frame, to ease the music under jingles
    void update(float dt);

private:
    engine::AudioManager& mAudio;
    SoundSettings mSettings;
    std::map<std::string, double> mLastPlayed;
    MusicFade mFade;
    float mMusicLevel = 1.0f;
    float mEffectsLevel = 1.0f;
    std::string mTrack; // What should be playing, once any fade is done
};
