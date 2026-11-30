#pragma once

#include <memory>
#include <string>

#include <engine/Scene.h>

#include "../Session.h"
#include "../combat/Arena.h"
#include "../input/PlayerInput.h"
#include "../ui/FighterView.h"
#include "../ui/InputDisplay.h"
#include "../ui/PixelCanvas.h"

// Training mode: the player against a dummy that can stand, crouch, jump and block, with hitboxes, frame stepping,
// frame advantage and live reloading of the frame data
class TrainingScene : public engine::Scene
{
public:
    TrainingScene(Session& session, PlayerInput& input, PixelCanvas& canvas) : mSession(session), mInput(input), mCanvas(canvas) {}

private:
    enum class DummyStance
    {
        Stand,
        Crouch,
        Jump
    };

    enum class DummyBlock
    {
        None,
        All
    };

    void onLoad() override;
    void onEnter() override;
    void onResume() override;
    void onFixedUpdate(double dt) override;
    void onUpdate(double frameDt, double alpha) override;
    void onRenderOffscreen() override;
    void onDraw2D() override;
    void onGui() override;

    void loadData();
    InputFrame makeDummyInput() const;
    void trackCombo();
    void drawGameHud() const; // In canvas pixels
    void drawTrainingOverlay() const; // In window pixels, over the canvas

    Session& mSession;
    PlayerInput& mInput;
    PixelCanvas& mCanvas;
    InputDisplay mDisplay;
    long long mTicks = 0;

    CharacterData mData;
    std::unique_ptr<Arena> mArena;
    std::string mLoadError;
    std::string mLoadMessage;
    int mLoadMessageFrames = 0;

    DummyStance mDummyStance = DummyStance::Stand;
    DummyBlock mDummyBlock = DummyBlock::None;
    bool mRefillHealth = true;
    bool mShowBoxes = false;
    bool mFrozen = false;
    bool mStepRequested = false;

    int mShownComboHits = 0;
    int mShownComboDamage = 0;
    int mComboShowFrames = 0;
    int mPrevDummyHits = 0;
};
