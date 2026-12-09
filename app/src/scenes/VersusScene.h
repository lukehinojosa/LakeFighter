#pragma once

#include <memory>

#include <engine/Scene.h>

#include "../audio/SoundBank.h"
#include "../audio/SoundCues.h"
#include "../input/PlayerInput.h"
#include "../ui/Menu.h"
#include "../ui/MenuView.h"
#include "../ui/PixelCanvas.h"
#include "../versus/VersusMatch.h"

// Two players head to head on the beach, P1 on the left and P2 on the right, first to three rounds
class VersusScene : public engine::Scene
{
public:
    VersusScene(PlayerInput& input, PlayerInput& secondInput, PixelCanvas& canvas, SoundBank& sounds)
        : mInput(input), mSecondInput(secondInput), mCanvas(canvas), mSounds(sounds)
    {
    }

private:
    enum class MenuMode
    {
        None,
        Pause,
        Results
    };

    void onLoad() override;
    void onEnter() override;
    void onResume() override;
    void onFixedUpdate(double dt) override;
    void onUpdate(double frameDt, double alpha) override;
    void onRenderOffscreen() override;
    void onDraw2D() override;

    void restart();
    MenuInput menuInput() const;
    bool startPressed() const;
    void openPause(const char* reason);
    void openResults();
    void closeMenu();
    void drawWorld() const;
    void drawHud() const;
    void drawRoundText() const;

    PlayerInput& mInput;
    PlayerInput& mSecondInput;
    PixelCanvas& mCanvas;
    SoundBank& mSounds;
    SoundCues mCues;

    CharacterData mPlayerData;
    std::string mLoadError;
    std::unique_ptr<VersusMatch> mMatch;
    VersusMatch::Phase mSeenPhase = VersusMatch::Phase::RoundIntro;
    long long mTicks = 0;
    int mUiTick = 0;

    MenuMode mMenuMode = MenuMode::None;
    const char* mPauseReason = "";
    Menu mMenu;
    MenuLayout mMenuLayout;
    Vector2 mLastMouse{};
};
