#pragma once

#include <string>
#include <vector>

#include <engine/Scene.h>

#include "../audio/SoundBank.h"
#include "../ending/Credits.h"
#include "../input/PlayerInput.h"
#include "../ui/PartyView.h"
#include "../ui/PixelCanvas.h"

// How the run went, given to the party when it follows one
struct PartyResult
{
    int score = 0;
    int collected = 0;
};

// The end of the game: the lake's native mussels dance to the victory music while the credits roll
class PartyScene : public engine::Scene
{
public:
    PartyScene(PlayerInput& input, PixelCanvas& canvas, SoundBank& sounds) : mInput(input), mCanvas(canvas), mSounds(sounds) {}

private:
    void onLoad() override;
    void onEnter() override;
    void onFixedUpdate(double dt) override;
    void onUpdate(double frameDt, double alpha) override;
    void onRenderOffscreen() override;
    void onDraw2D() override;

    bool isDone() const; // All the credits have gone by
    void followMusic(double frameDt);
    void drawCredits() const;

    PlayerInput& mInput;
    PixelCanvas& mCanvas;
    SoundBank& mSounds;

    std::vector<CreditLine> mCredits;
    std::vector<CreditLine> mLines; // The credits, with how the run went
    float mScroll = 0.0f;
    double mSeconds = 0.0; // Since arriving
    double mSongSeconds = 0.0; // Into the music
    bool mFast = false;
    bool mLeaving = false;
};
