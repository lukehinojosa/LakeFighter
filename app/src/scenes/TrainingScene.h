#pragma once

#include <deque>
#include <fstream>
#include <memory>
#include <string>

#include <engine/Scene.h>

#include "../Session.h"
#include "../audio/SoundBank.h"
#include "../audio/SoundCues.h"
#include "../combat/Arena.h"
#include "../input/PlayerInput.h"
#include "../ui/FighterView.h"
#include "../ui/InputDisplay.h"
#include "../ui/Menu.h"
#include "../ui/MenuView.h"
#include "../ui/PixelCanvas.h"

// Training mode: the player against a dummy that can stand, crouch, jump and block, with hitboxes, frame stepping,
// frame advantage, and a pause menu holding the options and a command list and live reloading of the frame data
class TrainingScene : public engine::Scene
{
public:
    TrainingScene(Session& session, PlayerInput& input, PixelCanvas& canvas, SoundBank& sounds) : mSession(session), mInput(input), mCanvas(canvas), mSounds(sounds) {}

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

    enum class PausePage
    {
        Main,
        Options,
        Commands
    };

    void loadData();
    InputFrame makeDummyInput() const;
    void trackCombo();
    void recordForLog(); // Before the arena steps
    void writeLog(); // After it, a few frames after each press
    void drawGameHud() const; // In canvas pixels
    void drawTrainingOverlay() const; // In window pixels, over the canvas

    void openPause(const std::string& reason);
    void closePause();
    void showPage(PausePage page, int selected = 0);
    void updatePause();
    void showNote(const std::string& note);
    void drawPause() const; // In canvas pixels

    Session& mSession;
    PlayerInput& mInput;
    PixelCanvas& mCanvas;
    SoundBank& mSounds;
    SoundCues mCues;
    InputDisplay mDisplay;
    long long mTicks = 0;

    CharacterData mData;
    std::unique_ptr<Arena> mArena;
    std::string mLoadError;
    std::string mLoadMessage;
    int mLoadMessageFrames = 0;

    int mDummyStance = (int)DummyStance::Stand; // Ints so the menu can cycle them
    int mDummyBlock = (int)DummyBlock::None;
    bool mRefillHealth = true;
    bool mInfiniteMeter = false;
    bool mDummyTechs = false;
    bool mShowBoxes = false;
    bool mFrozen = false;
    bool mStepRequested = false;

    bool mPaused = false;
    PausePage mPage = PausePage::Main;
    Menu mMenu;
    MenuLayout mMenuLayout;
    std::string mPauseReason;
    std::string mNote;
    int mNoteFrames = 0;
    Vector2 mLastMouse{};
    int mUiTick = 0;
    std::vector<CommandRow> mCommandRows;
    int mCommandScroll = 0; // First command list row on screen
    TouchScroller mTouchScroll;

    int mShownComboHits = 0;
    int mShownComboDamage = 0;
    int mComboShowFrames = 0;
    // Recent directions relative to facing, for the input log
    struct LoggedFrame
    {
        int direction = 5;
        bool fromStick = false;
        float stickAngle = 0.0f;
        ButtonMask pressed = 0;
    };
    std::deque<LoggedFrame> mRecent;
    std::ofstream mLog;
    std::string mLogPath;
    int mLoggedPresses = 0;
    int mLogCountdown = 0;

    int mThrowTechsSeen = 0;
    int mTechShowFrames = 0;
};
