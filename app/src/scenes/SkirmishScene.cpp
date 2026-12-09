#include "SkirmishScene.h"

#include <algorithm>
#include <cmath>

#include <raylib.h>

#include <core/Config.h>
#include <engine/SceneManager.h>

#include "../ui/Hud.h"
#include "../ui/LakeBackdrop.h"

namespace
{
    const int kResultsDelay = 75; // Frames between the last collect or the knockout and the results menu

    // The first stage's feel: one or two Strikers at a time, slow to react and slow to reattach
    EncounterSettings beachSettings()
    {
        EncounterSettings settings;
        settings.left = 576.0f;
        settings.right = 960.0f;
        settings.quota = 6;
        settings.maxOnScreen = 2;
        settings.attackers = 1;
        settings.reattachFrames = 600;
        settings.reattachHealth = 0.5f;
        settings.tier.reaction = 22;
        settings.tier.blockChance = 0.2f;
        settings.tier.antiAirChance = 0.15f;
        settings.tier.aggression = 0.4f;
        return settings;
    }
}

void SkirmishScene::onLoad()
{
    loadData();
}

void SkirmishScene::loadData()
{
    CharacterData player;
    CharacterData enemy;
    std::string error = loadCharacterFile(core::Config::findFile("characters/lampsilis.yaml"), player);
    if (error.empty())
    {
        error = loadCharacterFile(core::Config::findFile("characters/striker.yaml"), enemy);
    }
    if (!error.empty())
    {
        mLoadError = error;
        return;
    }
    mLoadError.clear();
    mEncounter.reset(); // Its fighters point into the old data
    mPlayerData = std::move(player);
    mEnemyData = std::move(enemy);
    mEncounter = std::make_unique<Encounter>(mPlayerData, mEnemyData, beachSettings(), (unsigned)GetRandomValue(1, 1 << 30));
}

void SkirmishScene::onEnter()
{
    mInput.takeGamepadLost();
    restart();
}

void SkirmishScene::onResume()
{
    mInput.resetTicks();
}

void SkirmishScene::restart()
{
    if (mEncounter)
    {
        mEncounter->reset();
    }
    mCues.reset();
    mInput.resetTicks();
    mTicks = 0;
    mPhase = Phase::Fighting;
    mPhaseFrames = 0;
    mResultsShown = false;
    mPaused = false;
    if (mEncounter)
    {
        mPopup.reset(*mEncounter);
    }
}

void SkirmishScene::onFixedUpdate(double)
{
    if (mPaused || mResultsShown || !mEncounter)
    {
        return;
    }
    mInput.sampleTick();
    ++mTicks;
    if (mPhase == Phase::Fighting)
    {
        mInput.markFighting();
    }
    mEncounter->tick(mPhase == Phase::Fighting ? mInput.getCurrent() : InputFrame{});
    mPopup.tick(*mEncounter);
    mCues.watch(*mEncounter);
    mSounds.play(mCues.take());

    if (mPhase == Phase::Fighting)
    {
        if (mEncounter->isPlayerDefeated())
        {
            mPhase = Phase::Defeated;
            mPhaseFrames = 0;
        }
        else if (mEncounter->isCleared())
        {
            mSounds.play("stage_clear");
            mPhase = Phase::Cleared;
            mPhaseFrames = 0;
        }
    }
    else if (++mPhaseFrames >= kResultsDelay)
    {
        showResults();
    }
}

void SkirmishScene::openPause(const std::string& reason)
{
    if (!mPaused)
    {
        mLastMouse = GetMousePosition();
    }
    mSounds.play("pause");
    mPaused = true;
    mPauseReason = reason;
    mMenu.clear();
    mMenuLayout = MenuLayout{};
    mMenuLayout.top = 60.0f;
    mMenuLayout.width = 140.0f;
    mMenu.addAction("Resume", [this]() { closePause(); });
    mMenu.addAction("Command list", [this]() { mCommands.open(); });
    mMenu.addAction("Restart", [this]() { restart(); });
    mMenu.addAction("Back to title", [this]() { switchTo("title", engine::SceneTransition::fade(0.6f)); });
#ifndef __EMSCRIPTEN__
    mMenu.addAction("Quit", [this]() { requestQuit(); });
#endif
}

void SkirmishScene::closePause()
{
    mPaused = false;
    mCommands.close();
    mInput.resetTicks(); // The button that closed the menu shouldn't also attack
}

void SkirmishScene::showResults()
{
    if (mPhase == Phase::Defeated)
    {
        mSounds.play("game_over");
    }
    mResultsShown = true;
    mLastMouse = GetMousePosition();
    mMenu.clear();
    mMenuLayout = MenuLayout{};
    mMenuLayout.top = 92.0f;
    mMenuLayout.width = 140.0f;
    mMenu.addAction(mPhase == Phase::Cleared ? "Play again" : "Retry", [this]() { restart(); });
    mMenu.addAction("Back to title", [this]() { switchTo("title", engine::SceneTransition::fade(0.6f)); });
}

void SkirmishScene::onUpdate(double, double)
{
    ++mUiTick;
    if (mResultsShown)
    {
        mMenu.update(mInput.getMenuInput());
        handleMenuMouse(mMenu, mMenuLayout, mCanvas, mLastMouse, mInput.getTouch());
        mSounds.playMenu(mMenu);
        return;
    }
    if (mInput.takeGamepadLost())
    {
        openPause("Controller disconnected");
        return;
    }
    if (mPaused && mCommands.isOpen())
    {
        const MenuInput& input = mInput.getMenuInput();
        if (mInput.pressedThisFrame(Button::Start) && !input.back)
        {
            closePause();
            return;
        }
        if (mEncounter)
        {
            const Fighter& fighter = mEncounter->getArena().getFighter(Encounter::PLAYER);
            if (!mCommands.update(buildCommandRows(mPlayerData, fighter.getCommandMoves(), mInput.getBindings(), mInput.getPadStyle()), input,
                                  mInput.getTouch(), mCanvas))
            {
                mSounds.play("menu_back");
            }
        }
        return;
    }
    if (mPaused)
    {
        const MenuInput& input = mInput.getMenuInput();
        if ((mInput.pressedThisFrame(Button::Start) && !input.back) || input.back || IsMouseButtonPressed(MOUSE_BUTTON_RIGHT))
        {
            mSounds.play("menu_back");
            closePause();
            return;
        }
        mMenu.update(input);
        handleMenuMouse(mMenu, mMenuLayout, mCanvas, mLastMouse, mInput.getTouch());
        mSounds.playMenu(mMenu);
        return;
    }
    if (mInput.pressedThisFrame(Button::Start))
    {
        openPause("");
        return;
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

void SkirmishScene::onRenderOffscreen()
{
    mCanvas.begin();
    drawWorld();
    drawHud();
    drawOverlay();
    mCanvas.end();
}

void SkirmishScene::onDraw2D()
{
    mCanvas.present();
}

void SkirmishScene::drawWorld() const
{
    float cameraX = mEncounter ? mEncounter->getSettings().left : 576.0f;
    LakeBackdrop::draw(cameraX, (float)getTime());
    if (!mEncounter)
    {
        return;
    }
    drawEncounter(*mEncounter, cameraX, (int)mTicks, mUiTick, mShowBoxes, mPhase == Phase::Fighting);
    mPopup.draw(cameraX);
}

void SkirmishScene::drawHud() const
{
    if (!mEncounter)
    {
        drawShadowTextWrapped("Couldn't load the fighters: " + mLoadError, 8, 8, PixelCanvas::WIDTH - 16, kHudWarning);
        return;
    }
    drawEncounterHud(*mEncounter, mEncounter->getScore(), (int)mTicks);
}

void SkirmishScene::drawOverlay() const
{
    if (mPhase == Phase::Cleared && !mResultsShown)
    {
        drawShadowTextCentred("SHORE CLEAR", 70, kHudHighlight, 20);
    }
    if (mPhase == Phase::Defeated && !mResultsShown)
    {
        drawShadowTextCentred("KNOCKED OUT", 70, kHudWarning, 20);
    }

    PadStyle style = mInput.getPadStyle();
    if (mResultsShown)
    {
        DrawRectangle(0, 0, PixelCanvas::WIDTH, PixelCanvas::HEIGHT, Fade(Color{ 8, 4, 20, 255 }, 0.55f));
        bool cleared = mPhase == Phase::Cleared;
        drawShadowTextCentred(cleared ? "SHORE CLEAR" : "KNOCKED OUT", 40, cleared ? kHudHighlight : kHudWarning, 20);
        if (mEncounter)
        {
            drawShadowTextCentred(TextFormat("Collected %d of %d    Score %d    Reattached %d", mEncounter->getCollected(),
                                             mEncounter->getSettings().quota, mEncounter->getScore(), mEncounter->getReattaches()),
                                  64, kHudText);
        }
        drawMenu(mMenu, cleared ? "WELL DONE" : "TRY AGAIN?", mMenuLayout, mUiTick);
        drawCentredLabel(confirmLabel(style) + ": select", PixelCanvas::HEIGHT - 14, kHudText);
        return;
    }
    if (mPaused && mCommands.isOpen())
    {
        mCommands.draw(style);
        return;
    }
    if (mPaused)
    {
        DrawRectangle(0, 0, PixelCanvas::WIDTH, PixelCanvas::HEIGHT, Fade(Color{ 8, 4, 20, 255 }, 0.55f));
        drawMenu(mMenu, "PAUSED", mMenuLayout, mUiTick);
        if (!mPauseReason.empty())
        {
            drawShadowTextCentred(mPauseReason, (int)mMenuLayout.top - 14, Color{ 255, 170, 110, 255 });
        }
        std::string resume = resumeLabel(style);
        drawCentredLabel(confirmLabel(style) + ": select   " + resume + ": resume", PixelCanvas::HEIGHT - 14, kHudText);
        return;
    }
    if (mTicks < 240 && mPhase == Phase::Fighting)
    {
        // A short reminder of the goal at the start
        float alpha = std::min(1.0f, (240 - mTicks) / 40.0f);
        drawShadowTextCentred("Beat the zebra mussels, then attack over them to collect", 46, Fade(kHudText, alpha));
    }
}
