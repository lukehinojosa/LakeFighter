#pragma once

#include <memory>
#include <string>

#include <engine/Scene.h>

#include "../audio/SoundBank.h"
#include "../audio/SoundCues.h"
#include "../input/PlayerInput.h"
#include "../stage/Encounter.h"
#include "../ui/EncounterView.h"
#include "../ui/Menu.h"
#include "../ui/MenuView.h"
#include "../ui/PixelCanvas.h"

// One locked screen of beach against waves of zebra mussel Strikers: beat them, collect them before they reattach,
// and clear the screen once the quota is collected
class SkirmishScene : public engine::Scene
{
public:
    SkirmishScene(PlayerInput& input, PixelCanvas& canvas, SoundBank& sounds) : mInput(input), mCanvas(canvas), mSounds(sounds) {}

private:
    enum class Phase
    {
        Fighting,
        Cleared,
        Defeated
    };

    void onLoad() override;
    void onEnter() override;
    void onResume() override;
    void onFixedUpdate(double dt) override;
    void onUpdate(double frameDt, double alpha) override;
    void onRenderOffscreen() override;
    void onDraw2D() override;

    void loadData();
    void restart();
    void openPause(const std::string& reason);
    void closePause();
    void showResults();
    void drawWorld() const;
    void drawHud() const;
    void drawOverlay() const;

    PlayerInput& mInput;
    PixelCanvas& mCanvas;
    SoundBank& mSounds;
    SoundCues mCues;

    CharacterData mPlayerData;
    CharacterData mEnemyData;
    std::unique_ptr<Encounter> mEncounter;
    std::string mLoadError;
    long long mTicks = 0;
    int mUiTick = 0;

    Phase mPhase = Phase::Fighting;
    int mPhaseFrames = 0;
    bool mResultsShown = false;
    bool mPaused = false;
    std::string mPauseReason;
    Menu mMenu;
    MenuLayout mMenuLayout;
    CommandListPage mCommands;
    Vector2 mLastMouse{};
    bool mShowBoxes = false;

    CollectPopup mPopup;
};
