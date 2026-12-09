#pragma once

#include <engine/Scene.h>

#include <string>
#include <vector>

#include "../Session.h"
#include "../audio/SoundBank.h"
#include "../input/PlayerInput.h"
#include "../ui/Menu.h"
#include "../ui/MenuView.h"
#include "../ui/PixelCanvas.h"

// The first screen: the game's name over a slow pan along the shore, and a menu driven by controller, keys or mouse
class TitleScene : public engine::Scene
{
public:
    TitleScene(Session& session, PlayerInput& input, PixelCanvas& canvas, SoundBank& sounds) : mSession(session), mInput(input), mCanvas(canvas), mSounds(sounds) {}

private:
    enum class MenuSwitch
    {
        None,
        Main,
        Stages,
        Training
    };

    // Which list the menu is showing
    enum class Page
    {
        Main,
        Stages,
        Training
    };

    void onLoad() override;
    void onUnload() override;
    void onEnter() override;
    void onRenderOffscreen() override;
    void onUpdate(double frameDt, double alpha) override;
    void onDraw2D() override;

    void buildMainMenu();
    void buildStageMenu();
    void buildTrainingMenu();
    void leaveFor(const char* scene);
    void startArcade(int stage);
    float introSeconds() const;

    Session& mSession;
    PlayerInput& mInput;
    PixelCanvas& mCanvas;
    SoundBank& mSounds;
    Menu mMenu;
    MenuLayout mLayout;
    Vector2 mLastMouse{};
    bool mLeaving = false;
    Page mPage = Page::Main;
    MenuSwitch mMenuSwitch = MenuSwitch::None;
    std::vector<std::string> mStageNames; // Read from the stage files when the stage select opens
    int mTick = 0;
    Texture2D mLogo{};
    bool mIntroPlaying = false;
    bool mIntroSeen = false; // Only the first visit, when the game opens, plays the intro
    double mIntroStart = 0.0;
};
