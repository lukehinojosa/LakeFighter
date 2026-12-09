#include "TitleIntro.h"

#include <algorithm>
#include <cmath>

#include "PixelCanvas.h"

namespace
{
    float easeInOut(float t)
    {
        return t * t * (3.0f - 2.0f * t);
    }

    // Overshoots a little before settling
    float easeOutBack(float t)
    {
        const float c = 0.8f;
        float u = t - 1.0f;
        return 1.0f + (c + 1.0f) * u * u * u + c * u * u;
    }
}

TitlePose TitleIntro::poseAt(float seconds, float logoHeight)
{
    TitlePose pose;
    const float centreX = PixelCanvas::WIDTH / 2.0f;
    const float restY = LOGO_TOP + logoHeight / 2.0f;
    const float introY = PixelCanvas::HEIGHT / 2.0f - 6.0f;
    pose.logoCentreX = centreX;
    pose.done = seconds >= END;
    if (pose.done)
    {
        pose.logoCentreY = restY;
        return pose;
    }
    float t = std::max(seconds, 0.0f);

    // It lands big, then swells a little on each bar of the fanfare
    float pop = std::clamp(t / 0.35f, 0.0f, 1.0f);
    float scale = INTRO_SCALE + 0.6f * (1.0f - easeOutBack(pop));
    if (t < MOVE_START)
    {
        float sinceBar = std::fmod(t, BAR_SECONDS);
        scale += 0.08f * std::exp(-sinceBar * 6.0f);
    }

    float move = easeInOut(std::clamp((t - MOVE_START) / (MOVE_END - MOVE_START), 0.0f, 1.0f));
    pose.logoScale = scale + (1.0f - scale) * move;
    pose.logoCentreY = introY + (restY - introY) * move;

    float card = std::clamp((t - (MOVE_END - 0.1f)) / CARD_SECONDS, 0.0f, 1.0f);
    const float below = 150.0f; // Far enough that the card starts off the bottom of the screen
    pose.cardOffset = card <= 0.0f ? (float)PixelCanvas::HEIGHT : below * (1.0f - easeOutBack(card));
    pose.hintAlpha = card;
    return pose;
}
