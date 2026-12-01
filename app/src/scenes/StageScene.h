#pragma once

#include <map>
#include <memory>
#include <string>
#include <vector>

#include <engine/Scene.h>

#include "../input/PlayerInput.h"
#include "../stage/StageDirector.h"
#include "../ui/EncounterView.h"
#include "../ui/Menu.h"
#include "../ui/MenuView.h"
#include "../ui/PixelCanvas.h"

// The arcade run: the stages from config/stages played in order, screen by screen along the shore, with
// continues after a knockout and a tally after each stage
class StageScene : public engine::Scene
{
public:
    StageScene(PlayerInput& input, PixelCanvas& canvas) : mInput(input), mCanvas(canvas) {}

private:
    enum class MenuMode
    {
        None,
        Pause,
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
    void restart();
    void openMenu(MenuMode mode, float top);
    void openPause(const std::string& reason);
    void closeMenu();
    void openContinue();
    void openResults();
    void drawWorld() const;
    void drawHud() const;
    void drawHints() const;
    void drawStageCard() const;
    void drawGoArrow() const;
    void drawTally() const;
    void drawOverlay() const;

    PlayerInput& mInput;
    PixelCanvas& mCanvas;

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
};
