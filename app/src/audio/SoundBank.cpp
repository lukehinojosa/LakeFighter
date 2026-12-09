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
}

void SoundBank::reloadSettings()
{
    std::string error = loadSoundSettings(core::Config::findFile("sounds.yaml"), mSettings);
    if (!error.empty())
    {
        TraceLog(LOG_WARNING, "SOUND: %s", error.c_str());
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
    mAudio.playSound(name, mSettings.volume * setting.volume, pitch);
}

void SoundBank::play(const std::vector<std::string>& names)
{
    for (const std::string& name : names)
    {
        play(name);
    }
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
