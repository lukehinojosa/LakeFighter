#include "StageScene.h"

#include <algorithm>
#include <any>
#include <cctype>
#include <cmath>
#include <ctime>
#include <filesystem>
#include <fstream>

#include <raylib.h>

#include <core/Config.h>
#include <engine/SceneManager.h>

#include "../stage/ArcadeData.h"
#include "../ui/ArcadeView.h"
#include "../ui/Hud.h"
#include "../ui/LakeBackdrop.h"
#include "PartyScene.h"

namespace
{
    const Color kDim{ 8, 4, 20, 255 };

    using Phase = StageDirector::Phase;

    void dimScreen(float amount)
    {
        DrawRectangle(0, 0, PixelCanvas::WIDTH, PixelCanvas::HEIGHT, Fade(kDim, amount));
    }

    // A new file for each run, named for when it started
    std::string newPlayLogPath()
    {
        std::time_t now = std::time(nullptr);
        std::tm local{};
#ifdef _WIN32
        localtime_s(&local, &now);
#else
        localtime_r(&now, &local);
#endif
        char name[64];
        std::strftime(name, sizeof(name), "playlogs/run-%Y%m%d-%H%M%S.txt", &local);
        return name;
    }
}

void StageScene::onLoad()
{
    loadData();
}

void StageScene::loadData()
{
    ArcadeData data;
    std::string error = data.load([](const std::string& file) { return core::Config::findFile(file); });
    if (!error.empty())
    {
        mLoadError = error;
        return;
    }

    mLoadError.clear();
    mDirector.reset(); // It points into the old data
    mPlayerData = std::move(data.player);
    mStages = std::move(data.stages);
    mEnemyData = std::move(data.enemies);
    makeDirector();
}

void StageScene::makeDirector()
{
    std::map<std::string, const CharacterData*> lookup;
    for (const auto& entry : mEnemyData)
    {
        lookup[entry.first] = &entry.second;
    }
    std::vector<const CharacterData*> players(std::clamp(mSession.players, 1, Encounter::MAX_PLAYERS), &mPlayerData);
    mDirector = std::make_unique<StageDirector>(players, mStages, lookup, (unsigned)GetRandomValue(1, 1 << 30));
}

MenuInput StageScene::menuInput() const
{
    MenuInput input = mInput.getMenuInput();
    if (twoPlayers())
    {
        const MenuInput& second = mSecondInput.getMenuInput();
        input.up = input.up || second.up;
        input.down = input.down || second.down;
        input.left = input.left || second.left;
        input.right = input.right || second.right;
        input.confirm = input.confirm || second.confirm;
        input.back = input.back || second.back;
    }
    return input;
}

bool StageScene::startPressed() const
{
    return mInput.pressedThisFrame(Button::Start) || (twoPlayers() && mSecondInput.pressedThisFrame(Button::Start));
}

void StageScene::onEnter()
{
    mInput.takeGamepadLost();
    mSecondInput.takeGamepadLost();
    if (mDirector && mDirector->getPlayerCount() != std::clamp(mSession.players, 1, Encounter::MAX_PLAYERS))
    {
        makeDirector();
    }
    restart();
}

void StageScene::onResume()
{
    mInput.resetTicks();
    mSecondInput.resetTicks();
}

void StageScene::restart()
{
    mSecondInput.resetTicks();
    if (mDirector)
    {
        mDirector->start(mSession.arcadeStage);
        mPopup.reset(mDirector->getEncounter());
    }
    mCues.reset();
    mInput.resetTicks();
    mTicks = 0;

    mPlayLog.reset();
    core::Config config;
    if (config.load(core::Config::findFile("game.yaml", "GAME_CONFIG")) && config.get("playtest.log", false))
    {
        mPlayLog = std::make_unique<PlayLog>();
        mPlayLogPath = newPlayLogPath();
    }
    mMenuMode = MenuMode::None;
}

void StageScene::onFixedUpdate(double)
{
    if (!mDirector || mMenuMode == MenuMode::Pause || mMenuMode == MenuMode::Commands)
    {
        return;
    }
    mInput.sampleTick();
    if (twoPlayers())
    {
        mSecondInput.sampleTick();
    }
    ++mTicks;
    Phase before = mDirector->getPhase();
    bool inControl = mMenuMode == MenuMode::None && (before == Phase::Fighting || before == Phase::Moving || before == Phase::Dueling || before == Phase::BossFight);
    std::vector<InputFrame> inputs;
    if (inControl)
    {
        mInput.markFighting();
        inputs.push_back(mInput.getCurrent());
        if (twoPlayers())
        {
            mSecondInput.markFighting();
            inputs.push_back(mSecondInput.getCurrent());
        }
    }
    mDirector->tick(inputs);
    mPopup.tick(mDirector->getEncounter());
    mCues.watch(*mDirector);
    if (mPlayLog && (mPlayLog->observe(*mDirector) || mTicks % 600 == 0))
    {
        savePlayLog();
    }
    mSounds.play(mCues.take());
    mSounds.playMusicFor(musicMoodFor(*mDirector));

    Phase after = mDirector->getPhase();
    if (after == before)
    {
        return;
    }
    if (after == Phase::Continue)
    {
        openContinue();
    }
    else if (after == Phase::GameOver || after == Phase::Complete)
    {
        openResults();
    }
}

void StageScene::savePlayLog() const
{
    std::error_code error;
    std::filesystem::create_directories(std::filesystem::path(mPlayLogPath).parent_path(), error);
    std::ofstream file(mPlayLogPath, std::ios::trunc);
    file << mPlayLog->toText();
}

void StageScene::openMenu(MenuMode mode, float top)
{
    mMenuMode = mode;
    mLastMouse = GetMousePosition();
    mMenu.clear();
    mMenuLayout = MenuLayout{};
    mMenuLayout.top = top;
    mMenuLayout.width = 140.0f;
}

void StageScene::openPause(const std::string& reason, int selected)
{
    if (mMenuMode != MenuMode::Commands)
    {
        mSounds.play("pause");
    }
    mPauseReason = reason;
    openMenu(MenuMode::Pause, 60.0f);
    mMenu.addAction("Resume", [this]() { closeMenu(); });
    mMenu.addAction("Command list", [this]() { openCommands(); });
    mMenu.addAction("Restart run", [this]() { restart(); });
    mMenu.addAction("Back to title", [this]() { switchTo("title", engine::SceneTransition::fade(0.6f)); });
#ifndef __EMSCRIPTEN__
    mMenu.addAction("Quit", [this]() { requestQuit(); });
#endif
    mMenu.select(selected);
}

void StageScene::openCommands()
{
    mMenuMode = MenuMode::Commands;
    mCommandScroll = 0;
    mTouchScroll.reset();
    mCommandRows = buildCommandRows(mPlayerData, mDirector->getEncounter().getArena().getFighter(Encounter::PLAYER).getCommandMoves(),
                                    mInput.getBindings(), mInput.getPadStyle());
}

void StageScene::closeMenu()
{
    mMenuMode = MenuMode::None;
    mInput.resetTicks(); // The button that closed the menu shouldn't also attack
    mSecondInput.resetTicks();
}

void StageScene::openContinue()
{
    openMenu(MenuMode::Continue, 118.0f);
    mMenu.addAction("Continue", [this]() {
        mDirector->continueRun();
        mPopup.reset(mDirector->getEncounter());
        closeMenu();
    });
    mMenu.addAction("Give up", [this]() {
        mDirector->giveUp();
        openResults();
    });
}

void StageScene::openResults()
{
    bool won = mDirector && mDirector->getPhase() == Phase::Complete;
    openMenu(MenuMode::Results, won ? 160.0f : 112.0f);
    if (won)
    {
        mMenu.addAction("Join the party", [this]() {
            switchTo("party", std::any(PartyResult{ mDirector->getScore(), mDirector->getTotalCollected() }), engine::SceneTransition::fade(2.0f));
        });
    }
    else
    {
        mMenu.addAction("Play again", [this]() { restart(); });
    }
    mMenu.addAction("Back to title", [this]() { switchTo("title", engine::SceneTransition::fade(0.6f)); });
}

void StageScene::onUpdate(double, double)
{
    ++mUiTick;
    if (!mDirector)
    {
        if (menuInput().confirm || menuInput().back || startPressed())
        {
            switchTo("title", engine::SceneTransition::fade(0.6f));
        }
        return;
    }
    if (mMenuMode == MenuMode::Results || mMenuMode == MenuMode::Continue)
    {
        mMenu.update(menuInput());
        handleMenuMouse(mMenu, mMenuLayout, mCanvas, mLastMouse, mInput.getTouch());
        mSounds.playMenu(mMenu);
        return;
    }
    if (mInput.takeGamepadLost() || (twoPlayers() && mSecondInput.takeGamepadLost()))
    {
        openPause("Controller disconnected");
        return;
    }
    if (mMenuMode == MenuMode::Commands)
    {
        const MenuInput& input = menuInput();
        if (startPressed() && !input.back)
        {
            closeMenu();
            return;
        }
        if (input.back || input.confirm || IsMouseButtonPressed(MOUSE_BUTTON_RIGHT))
        {
            mSounds.play("menu_back");
            openPause(mPauseReason, 1);
            return;
        }
        mCommandRows = buildCommandRows(mPlayerData, mDirector->getEncounter().getArena().getFighter(Encounter::PLAYER).getCommandMoves(),
                                        mInput.getBindings(), mInput.getPadStyle()); // The buttons follow the device in hand
        int dragged = mTouchScroll.rows(mInput.getTouch(), mCanvas, 12.0f);
        mCommandScroll = scrollCommandList(mCommandScroll + dragged, input, (int)mCommandRows.size());
        return;
    }
    if (mMenuMode == MenuMode::Pause)
    {
        const MenuInput& input = menuInput();
        if (startPressed() || input.back || IsMouseButtonPressed(MOUSE_BUTTON_RIGHT))
        {
            mSounds.play("menu_back");
            closeMenu();
            return;
        }
        mMenu.update(input);
        handleMenuMouse(mMenu, mMenuLayout, mCanvas, mLastMouse, mInput.getTouch());
        mSounds.playMenu(mMenu);
        return;
    }
    if (startPressed())
    {
        openPause("");
        return;
    }
    if (mDirector->getPhase() == Phase::StageClear && menuInput().confirm)
    {
        mDirector->advance();
        if (mDirector->getPhase() == Phase::Complete)
        {
            openResults(); // Skipping the last tally finishes the run here, outside the fixed update that watches for it
        }
    }
    if (IsKeyPressed(KEY_F1))
    {
        mShowBoxes = !mShowBoxes;
    }
    if (IsKeyPressed(KEY_F5))
    {
        loadData();
        mSounds.reloadSettings();
        restart();
    }
}

void StageScene::onRenderOffscreen()
{
    mCanvas.begin();
    drawWorld();
    drawHud();
    drawOverlay();
    mCanvas.end();
}

void StageScene::onDraw2D()
{
    mCanvas.present();
}

ArcadeViewOptions StageScene::viewOptions() const
{
    ArcadeViewOptions options;
    options.ticks = mTicks;
    options.uiTick = mUiTick;
    options.showBoxes = mShowBoxes;
    options.time = (float)getTime();
    options.advanceLabel = confirmLabel(mInput.getPadStyle());
    return options;
}

void StageScene::drawWorld() const
{
    float cameraX = mDirector ? mDirector->getCameraX() : 0.0f;
    if (!mDirector)
    {
        LakeBackdrop::draw(std::round(cameraX), (float)getTime());
        return;
    }
    drawArcadeWorld(*mDirector, mPopup, viewOptions());
}

void StageScene::drawHud() const
{
    if (!mDirector)
    {
        drawShadowText("Couldn't load the stages:", 8, 8, kHudWarning);
        drawShadowTextWrapped(mLoadError, 8, 22, PixelCanvas::WIDTH - 16, kHudWarning);
        return;
    }
    drawArcadeHud(*mDirector, viewOptions());
}

void StageScene::drawOverlay() const
{
    if (!mDirector)
    {
        drawCentredLabel(confirmLabel(mInput.getPadStyle()) + ": back to title", PixelCanvas::HEIGHT - 14, kHudText);
        return;
    }
    PadStyle style = mInput.getPadStyle();
    ArcadeViewOptions options = viewOptions();
    drawArcadePhase(*mDirector, options);

    if (mMenuMode == MenuMode::Continue || mMenuMode == MenuMode::Results)
    {
        drawMenu(mMenu, "", mMenuLayout, mUiTick);
        drawCentredLabel(confirmLabel(style) + ": select", PixelCanvas::HEIGHT - 14, kHudText);
    }
    else if (mMenuMode == MenuMode::Commands)
    {
        dimScreen(0.55f);
        drawCommandListPage(mCommandRows, mCommandScroll, style);
    }
    else if (mMenuMode == MenuMode::Pause)
    {
        dimScreen(0.55f);
        drawMenu(mMenu, "PAUSED", mMenuLayout, mUiTick);
        if (!mPauseReason.empty())
        {
            drawShadowTextCentred(mPauseReason, (int)mMenuLayout.top - 14, Color{ 255, 170, 110, 255 });
        }
        std::string resume = resumeLabel(style);
        drawCentredLabel(confirmLabel(style) + ": select   " + resume + ": resume", PixelCanvas::HEIGHT - 14, kHudText);
    }
}
