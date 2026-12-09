#include "PartyScene.h"

#include <algorithm>
#include <cmath>

#include <core/Config.h>

#include "../ending/Dance.h"
#include "../ui/Hud.h"
#include "../ui/MenuView.h"

namespace
{
    const double kSinkSeconds = 4.5;
    const double kTitleStart = 3.0;
    const double kCreditsStart = 8.0;
    const float kScrollSpeed = 14.0f; // Pixels per second
    const float kFastScroll = 5.0f; // Times as fast while a button is held
    const int kLineHeight = 12;
    const float kTop = 44.0f; // Credits fade in and out between these rows
    const float kBottom = 124.0f;
    const double kDriftAllowed = 0.1; // Seconds the dancing can be out from the music before it jumps to catch up
}

void PartyScene::onLoad()
{
    std::string error = loadCredits(core::Config::findFile("credits.yaml"), mCredits);
    if (!error.empty())
    {
        TraceLog(LOG_WARNING, "CREDITS: %s", error.c_str());
    }
}

void PartyScene::onEnter()
{
    mLines = mCredits;
    if (const PartyResult* pResult = findParameter<PartyResult>())
    {
        mLines.push_back({});
        mLines.push_back({ "Zebra mussels collected", true });
        mLines.push_back({ std::to_string(pResult->collected), false });
        mLines.push_back({});
        mLines.push_back({ "Final score", true });
        mLines.push_back({ std::to_string(pResult->score), false });
    }
    mScroll = 0.0f;
    mSeconds = 0.0;
    mSongSeconds = 0.0;
    mFast = false;
    mLeaving = false;
    mInput.resetTicks();
    mSounds.playMusicFor(MusicMood::Ending);
}

bool PartyScene::isDone() const
{
    return mScroll > kBottom - kTop + (float)mLines.size() * kLineHeight;
}

void PartyScene::onFixedUpdate(double dt)
{
    mInput.sampleTick();
    mFast = (mInput.getCurrent().held & ~maskOf(Button::Start)) != 0;
    mSeconds += dt;
    if (mSeconds > kCreditsStart)
    {
        mScroll += (float)dt * kScrollSpeed * (mFast ? kFastScroll : 1.0f);
    }
}

void PartyScene::followMusic(double frameDt)
{
    mSongSeconds += frameDt;
    double heard = mSounds.getEndingSeconds();
    if (heard < 0.0)
    {
        return;
    }
    double drift = heard - mSongSeconds;
    mSongSeconds += std::fabs(drift) > kDriftAllowed ? drift : drift * 0.1;
}

void PartyScene::onUpdate(double frameDt, double)
{
    followMusic(frameDt);
    bool leave = mInput.pressedThisFrame(Button::Start) || mInput.getMenuInput().back || (isDone() && (mInput.menuConfirmPressed() || mInput.getTouch().wasTapped()));
    leave = leave || (isDone() && mInput.getMenuInput().confirm);
    if (leave && !mLeaving)
    {
        mLeaving = true;
        mSounds.play("menu_select");
        switchTo("title", engine::SceneTransition::fade(1.2f));
    }
}

void PartyScene::onRenderOffscreen()
{
    PartyFrame frame;
    frame.beat = VictorySong::beatAt(mSongSeconds);
    frame.energy = VictorySong::energyAt(mSongSeconds);
    frame.time = (float)mSeconds;
    frame.sunk = (float)std::min(1.0, mSeconds / kSinkSeconds);
    mCanvas.begin();
    drawParty(frame);
    drawCredits();
    mCanvas.end();
}

void PartyScene::onDraw2D()
{
    mCanvas.present();
}

void PartyScene::drawCredits() const
{
    float titleAlpha = (float)std::clamp(std::min(mSeconds - kTitleStart, kCreditsStart - mSeconds), 0.0, 1.0);
    if (titleAlpha > 0.0f)
    {
        drawShadowTextCentred("THE LAKE IS SAFE", 64, Fade(kHudHighlight, titleAlpha), 20);
        drawShadowTextCentred("Everyone is invited.", 90, Fade(kHudText, titleAlpha));
    }
    for (int index = 0; index < (int)mLines.size(); ++index)
    {
        float y = kBottom + (float)(index * kLineHeight) - mScroll;
        float alpha = std::clamp(std::min(y - kTop, kBottom - y) / 14.0f, 0.0f, 1.0f);
        if (mSeconds > kCreditsStart && alpha > 0.0f && !mLines[index].text.empty())
        {
            drawShadowTextCentred(mLines[index].text, (int)std::round(y), Fade(mLines[index].heading ? kHudHighlight : kHudText, alpha));
        }
    }

    PadStyle style = mInput.getPadStyle();
    if (isDone())
    {
        drawShadowTextCentred("THANK YOU FOR PLAYING", 66, kHudHighlight, 20);
        drawCentredLabel(confirmLabel(style) + ": back to title", 94, kHudText);
    }
    else if (mSeconds > kCreditsStart && mSeconds < kCreditsStart + 6.0)
    {
        drawCentredLabel("Hold an attack: faster    " + startLabel(style) + ": skip", PixelCanvas::HEIGHT - 14, kHudText);
    }
}
