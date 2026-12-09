#include "SoundBank.h"

#include <raylib.h>

#include <core/Config.h>

namespace
{
    const double kRepeatGap = 0.04; // Seconds before the same sound can start again, so a pile-up doesn't get loud
}

void SoundBank::load()
{
    reloadSettings();
    for (const auto& entry : mSettings.sounds)
    {
        std::string path = "assets/sounds/" + entry.first + ".wav";
        if (!mAudio.loadSound(entry.first, path))
        {
            TraceLog(LOG_WARNING, "SOUND: couldn't load %s", path.c_str());
        }
    }
    for (const auto& entry : mSettings.music)
    {
        std::string path = "assets/music/" + entry.first + ".ogg";
        if (!mAudio.loadMusic(entry.first, path, entry.second.loopFrom))
        {
            TraceLog(LOG_WARNING, "SOUND: couldn't load %s", path.c_str());
        }
    }
}

void SoundBank::reloadSettings()
{
    std::string before = mSettings.background;
    std::string error = loadSoundSettings(core::Config::findFile("sounds.yaml"), mSettings);
    if (!error.empty())
    {
        TraceLog(LOG_WARNING, "SOUND: %s", error.c_str());
    }
    else if (mSettings.background != before && mTrack == before)
    {
        playBackground();
    }
}

void SoundBank::play(const std::string& name)
{
    auto found = mSettings.sounds.find(name);
    if (found == mSettings.sounds.end())
    {
        return;
    }
    double now = GetTime();
    auto last = mLastPlayed.find(name);
    if (last != mLastPlayed.end() && now - last->second < kRepeatGap)
    {
        return;
    }
    mLastPlayed[name] = now;
    const SoundSetting& setting = found->second;
    float pitch = 1.0f + setting.vary * (float)GetRandomValue(-100, 100) / 100.0f;
    if (mEffectsLevel <= 0.0f)
    {
        return;
    }
    mAudio.playSound(name, mSettings.volume * setting.volume * mEffectsLevel, pitch);
    mFade.duck(setting.duck);
}

void SoundBank::play(const std::vector<std::string>& names)
{
    for (const std::string& name : names)
    {
        play(name);
    }
}

void SoundBank::playMusic(const std::string& name, bool cut)
{
    mTrack = name;
    bool playing = mAudio.getCurrentMusic() == name;
    if (mAudio.getCurrentMusic().empty() || (cut && !playing))
    {
        mAudio.playMusic(name);
        mFade.startTrack();
    }
    else if (!playing)
    {
        mFade.leaveTrack();
    }
    else
    {
        mFade.startTrack(); // It may have been on its way out
    }
}

void SoundBank::playBackground()
{
    playMusic(mSettings.background);
}

void SoundBank::playMusicFor(MusicMood mood)
{
    switch (mood)
    {
    case MusicMood::Background:
        playBackground();
        break;
    case MusicMood::Battle:
        playMusic(mSettings.battle, true);
        break;
    case MusicMood::Ending:
        playMusic(mSettings.ending);
        break;
    }
}

float SoundBank::getBackgroundSeconds() const
{
    return mAudio.getCurrentMusic() == mSettings.background ? mAudio.getMusicSeconds() : -1.0f;
}

float SoundBank::getEndingSeconds() const
{
    return mAudio.getCurrentMusic() == mSettings.ending ? mAudio.getMusicSeconds() : -1.0f;
}

void SoundBank::update(float dt)
{
    mFade.update(dt, mSettings.duckedMusic);
    if (mFade.isTrackOver())
    {
        mAudio.playMusic(mTrack);
        mFade.startTrack();
    }
    auto found = mSettings.music.find(mAudio.getCurrentMusic());
    if (found != mSettings.music.end())
    {
        mAudio.setMusicVolume(found->second.volume * mFade.getLevel() * mMusicLevel);
    }
}

void SoundBank::setVolumes(float master, float music, float effects)
{
    mAudio.setMasterVolume(master);
    mMusicLevel = music;
    mEffectsLevel = effects;
}

void SoundBank::playMenu(Menu& menu)
{
    switch (menu.takeFeedback())
    {
    case Menu::Feedback::Moved:
        play("menu_move");
        break;
    case Menu::Feedback::Chose:
        play("menu_select");
        break;
    case Menu::Feedback::None:
        break;
    }
}
