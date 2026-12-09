#pragma once

#include <memory>

#include <engine/Scene.h>

#include "../Session.h"
#include "../audio/SoundBank.h"
#include "../audio/SoundCues.h"
#include "../input/PlayerInput.h"
#include "../ui/Menu.h"
#include "../ui/MenuView.h"
#include "../ui/PixelCanvas.h"
#include "../versus/VersusMatch.h"

// A local versus match on one device: one on one or two on two, set up by the VersusSetup it opens with
class VersusScene : public engine::Scene
{
public:
    VersusScene(PlayerInputs& inputs, PixelCanvas& canvas, SoundBank& sounds)
        : mInputs(inputs), mCanvas(canvas), mSounds(sounds)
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
    int startPresser() const; // Who pressed Start this frame, or -1
    void openPause(const char* reason);
    void openResults();
    void closeMenu();
    void changeSides();

    PlayerInputs& mInputs;
    PixelCanvas& mCanvas;
    SoundBank& mSounds;
    SoundCues mCues;

    CharacterData mPlayerData;
    std::string mLoadError;
    VersusSetup mSetup;
    std::unique_ptr<VersusMatch> mMatch;
    VersusMatch::Phase mSeenPhase = VersusMatch::Phase::RoundIntro;
    long long mTicks = 0;
    int mUiTick = 0;

    MenuMode mMenuMode = MenuMode::None;
    const char* mPauseReason = "";
    Menu mMenu;
    MenuLayout mMenuLayout;
    CommandListPage mCommands;
    int mPausedBy = 0; // Whose buttons the command list shows
    Vector2 mLastMouse{};
};
