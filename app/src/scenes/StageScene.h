#pragma once

#include <map>
#include <memory>
#include <string>
#include <vector>

#include <engine/Scene.h>

#include "../Session.h"
#include "../audio/SoundBank.h"
#include "../audio/SoundCues.h"
#include "../input/PlayerInput.h"
#include "../stage/PlayLog.h"
#include "../stage/StageDirector.h"
#include "../ui/EncounterView.h"
#include "../ui/Menu.h"
#include "../ui/MenuView.h"
#include "../ui/PixelCanvas.h"

// The arcade run: the stages from config/stages played in order, screen by screen along the shore, with
// continues after a knockout and a tally after each stage. Played alone, or by two players side by side when the
// session says so.
class StageScene : public engine::Scene
{
public:
    StageScene(Session& session, PlayerInput& input, PlayerInput& secondInput, PixelCanvas& canvas, SoundBank& sounds)
        : mSession(session), mInput(input), mSecondInput(secondInput), mCanvas(canvas), mSounds(sounds)
    {
    }

private:
    enum class MenuMode
    {
        None,
        Pause,
        Commands, // The command list, opened from the pause menu
        Continue,
        Results
    };

    void onLoad() override;
    void onEnter() override;
    void onResume() override;
    void onFixedUpdate(double dt) override;
    void onUpdate(double frameDt, double alpha) override;
    void onRenderOffscreen() override;
    void onDraw2D() override;

    void loadData();
    void makeDirector();
    void restart();
    MenuInput menuInput() const; // Either player can work the menus
    bool startPressed() const;
    bool twoPlayers() const { return mDirector && mDirector->getPlayerCount() > 1; }
    void savePlayLog() const;
    void openMenu(MenuMode mode, float top);
    void openPause(const std::string& reason, int selected = 0);
    void openCommands();
    void closeMenu();
    void openContinue();
    void openResults();
    void drawWorld() const;
    void drawHud() const;
    void drawDuelHud() const;
    void drawRoundCard() const;
    void drawRoundResult() const;
    void drawHints() const;
    void drawStageCard() const;
    void drawGoArrow() const;
    void drawTally() const;
    void drawEnding() const;
    void drawOverlay() const;

    Session& mSession;
    PlayerInput& mInput;
    PlayerInput& mSecondInput;
    PixelCanvas& mCanvas;
    SoundBank& mSounds;
    SoundCues mCues;

    CharacterData mPlayerData;
    std::map<std::string, CharacterData> mEnemyData; // By character file name
    std::vector<StageData> mStages;
    std::unique_ptr<StageDirector> mDirector;
    std::string mLoadError;
    long long mTicks = 0;
    int mUiTick = 0;

    MenuMode mMenuMode = MenuMode::None;
    std::string mPauseReason;
    Menu mMenu;
    MenuLayout mMenuLayout;
    Vector2 mLastMouse{};
    bool mShowBoxes = false;
    CollectPopup mPopup;
    std::vector<CommandRow> mCommandRows;
    int mCommandScroll = 0;
    std::unique_ptr<PlayLog> mPlayLog; // Only when playtest.log is on in game.yaml
    std::string mPlayLogPath;
};
