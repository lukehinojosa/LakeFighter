#pragma once

#include <engine/Scene.h>

#include <string>
#include <vector>

#include "../Session.h"
#include "../input/PlayerInput.h"
#include "../ui/Menu.h"
#include "../ui/MenuView.h"
#include "../ui/PixelCanvas.h"

// The first screen: the game's name over a slow pan along the shore, and a menu driven by controller, keys or mouse
class TitleScene : public engine::Scene
{
public:
    TitleScene(Session& session, PlayerInput& input, PixelCanvas& canvas) : mSession(session), mInput(input), mCanvas(canvas) {}

private:
    enum class MenuSwitch
    {
        None,
        Main,
        Stages
    };

    void onEnter() override;
    void onRenderOffscreen() override;
    void onUpdate(double frameDt, double alpha) override;
    void onDraw2D() override;

    void buildMainMenu();
    void buildStageMenu();
    void startArcade(int stage);

    Session& mSession;
    PlayerInput& mInput;
    PixelCanvas& mCanvas;
    Menu mMenu;
    MenuLayout mLayout;
    Vector2 mLastMouse{};
    bool mLeaving = false;
    bool mInStageMenu = false;
    MenuSwitch mMenuSwitch = MenuSwitch::None;
    std::vector<std::string> mStageNames; // Read from the stage files when the stage select opens
    int mTick = 0;
};
