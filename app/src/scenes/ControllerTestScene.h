#pragma once

#include <fstream>
#include <string>

#include <engine/Scene.h>

#include "../input/PlayerInput.h"
#include "../ui/PixelCanvas.h"

// Shows what the controller sends, raw and as the game reads it, for checking controllers that act strangely.
// Every change is written to controller_log.txt next to the game.
class ControllerTestScene : public engine::Scene
{
public:
    ControllerTestScene(PlayerInput& input, PixelCanvas& canvas) : mInput(input), mCanvas(canvas) {}

private:
    void onEnter() override;
    void onExit() override;
    void onUpdate(double frameDt, double alpha) override;
    void onRenderOffscreen() override;
    void onDraw2D() override;

    void startLog();
    std::string describeState() const; // One line of everything pressed, for the log

    PlayerInput& mInput;
    PixelCanvas& mCanvas;
    std::ofstream mLog;
    std::string mLogPath;
    std::string mLastState;
    int mLoggedGamepad = -2;
    bool mLeaving = false;
};
