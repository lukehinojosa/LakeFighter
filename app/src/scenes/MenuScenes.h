#pragma once

#include <engine/Scene.h>

#include "../input/PlayerInput.h"
#include "../ui/PixelCanvas.h"

// The first screen: the game's name over a slow pan along the shore, and a way in
class TitleScene : public engine::Scene
{
public:
    TitleScene(PlayerInput& input, PixelCanvas& canvas) : mInput(input), mCanvas(canvas) {}

private:
    void onEnter() override;
    void onRenderOffscreen() override;
    void onUpdate(double frameDt, double alpha) override;
    void onDraw2D() override;
    void onGui() override;

    PlayerInput& mInput;
    PixelCanvas& mCanvas;
    bool mFocusMenu = false;
};

// Drawn over the paused game, which stays on screen behind it. A string parameter says why it paused.
class PauseScene : public engine::Scene
{
public:
    explicit PauseScene(PlayerInput& input) : mInput(input) {}

private:
    bool isOverlay() const override { return true; }
    void onEnter() override;
    void onUpdate(double frameDt, double alpha) override;
    void onDraw2D() override;
    void onGui() override;

    PlayerInput& mInput;
    bool mFocusMenu = false;
};
