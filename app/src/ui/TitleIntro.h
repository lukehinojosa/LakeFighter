#pragma once

// Where the title screen's logo and menu card are while the game opens, timed to the main theme's opening fanfare
struct TitlePose
{
    float logoCentreX = 0.0f;
    float logoCentreY = 0.0f;
    float logoScale = 1.0f;
    float cardOffset = 0.0f; // Canvas pixels below its resting place
    float hintAlpha = 1.0f;
    bool done = true;
};

namespace TitleIntro
{
    constexpr float BAR_SECONDS = 240.0f / 164.0f; // The main theme's tempo
    constexpr float MOVE_START = 3.0f * BAR_SECONDS; // The logo leaves the middle for the fanfare's last bar
    constexpr float MOVE_END = 4.0f * BAR_SECONDS;
    constexpr float CARD_SECONDS = 0.55f;
    constexpr float END = MOVE_END + CARD_SECONDS;
    constexpr float LOGO_TOP = 4.0f; // Where the logo's top edge rests, at its own size
    constexpr float INTRO_SCALE = 2.0f;

    TitlePose poseAt(float seconds, float logoHeight);
}
