#pragma once

#include <array>

#include <engine/Scene.h>

#include "../Session.h"
#include "../audio/SoundBank.h"
#include "../input/PlayerInput.h"
#include "../ui/PixelCanvas.h"

// Shows every device at once, the keyboard and three controllers, with a stick that follows the direction held and
// each game button lighting up with what it's bound to. Every button is being tested, so leaving takes a hold.
class InputTestScene : public engine::Scene
{
public:
    InputTestScene(Session& session, PlayerInputs& inputs, PixelCanvas& canvas, SoundBank& sounds)
        : mSession(session), mInputs(inputs), mCanvas(canvas), mSounds(sounds)
    {
    }

    static constexpr int ROWS = 4;
    static constexpr float HOLD_TO_LEAVE = 1.0f; // Seconds

private:
    void onEnter() override;
    void onExit() override;
    void onFixedUpdate(double dt) override;
    void onUpdate(double frameDt, double alpha) override;
    void onRenderOffscreen() override;
    void onDraw2D() override;

    void seatDevices();
    InputDevice deviceFor(int row) const;
    bool isConnected(int row) const;
    void drawRow(int row) const;
    void leave();

    Session& mSession;
    PlayerInputs& mInputs;
    PixelCanvas& mCanvas;
    SoundBank& mSounds;

    float mHeld = 0.0f; // How long Start or Esc has been held
    std::array<int, ROWS> mLitFrames{}; // A brief glow when a row's device does anything
    bool mLeaving = false;
};
