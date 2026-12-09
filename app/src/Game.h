#pragma once

#include <engine/Game.h>

#include "Session.h"
#include "audio/SoundBank.h"
#include "input/PlayerInput.h"
#include "ui/PixelCanvas.h"

// Adds the game's scenes and starts on the title; the scene manager drives them from there. Owns what the scenes
// share for the whole run, which outlasts any one scene.
class Game : public engine::Game
{
public:
    explicit Game(engine::GameConfig config);

private:
    void onInit() override;
    void onShutdown() override;
    void onBeginFrame(double frameDt) override;
    void onDraw2D() override;

    Session mSession;
    PlayerInput mPlayerInput;
    PlayerInput mSecondInput; // The others are only read while several play
    PlayerInput mThirdInput;
    PlayerInput mFourthInput;
    PlayerInputs mInputs;
    PixelCanvas mCanvas;
    SoundBank mSounds;
};
