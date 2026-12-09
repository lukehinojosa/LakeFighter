#include "VersusScene.h"

#include <algorithm>
#include <string>

#include <raylib.h>

#include <core/Config.h>
#include <engine/SceneManager.h>

#include "../ui/Hud.h"
#include "../ui/VersusView.h"

namespace
{
    using Phase = VersusMatch::Phase;
    const engine::SceneTransition kFade = engine::SceneTransition::fade(0.6f);
}

void VersusScene::onLoad()
{
    mLoadError = loadCharacterFile(core::Config::findFile("characters/lampsilis.yaml"), mPlayerData);
}

void VersusScene::onEnter()
{
    mSetup = getParameter<VersusSetup>(VersusSetup{});
    mSetup.players = std::clamp(mSetup.players, 2, VersusMatch::MAX_PLAYERS);
    if (mLoadError.empty())
    {
        std::vector<const CharacterData*> players(mSetup.players, &mPlayerData);
        std::vector<int> teams(mSetup.teams.begin(), mSetup.teams.begin() + mSetup.players);
        mMatch = std::make_unique<VersusMatch>(players, teams, mSetup.rules);
    }
    for (int player = 0; player < mSetup.players; ++player)
    {
        mInputs[player]->takeGamepadLost();
    }
    restart();
}

void VersusScene::onResume()
{
    for (PlayerInput* pInput : mInputs)
    {
        pInput->resetTicks();
    }
}

void VersusScene::restart()
{
    if (mMatch)
    {
        mMatch->start();
        mSeenPhase = mMatch->getPhase();
        mSounds.play("round_start");
    }
    mCues.reset();
    onResume();
    mTicks = 0;
    mMenuMode = MenuMode::None;
}

MenuInput VersusScene::menuInput() const
{
    MenuInput input;
    for (int player = 0; player < mSetup.players; ++player)
    {
        const MenuInput& one = mInputs[player]->getMenuInput();
        input.up = input.up || one.up;
        input.down = input.down || one.down;
        input.left = input.left || one.left;
        input.right = input.right || one.right;
        input.confirm = input.confirm || one.confirm;
        input.back = input.back || one.back;
    }
    return input;
}

bool VersusScene::startPressed() const
{
    return startPresser() >= 0;
}

int VersusScene::startPresser() const
{
    for (int player = 0; player < mSetup.players; ++player)
    {
        if (mInputs[player]->pressedThisFrame(Button::Start))
        {
            return player;
        }
    }
    return -1;
}

void VersusScene::changeSides()
{
    switchTo("multiplayer", std::any(std::string(mSetup.players > 2 ? "seats4" : "seats2")), kFade);
}

void VersusScene::openPause(const char* reason)
{
    mSounds.play("pause");
    mPauseReason = reason;
    mMenuMode = MenuMode::Pause;
    mLastMouse = GetMousePosition();
    mMenu.clear();
    mMenuLayout = MenuLayout{};
    mMenuLayout.top = 60.0f;
    mMenuLayout.width = 140.0f;
    mMenu.addAction("Resume", [this]() { closeMenu(); });
    mMenu.addAction("Command list", [this]() { mCommands.open(); });
    mMenu.addAction("Restart match", [this]() { restart(); });
    mMenu.addAction("Change sides", [this]() { changeSides(); });
    mMenu.addAction("Back to title", [this]() { switchTo("title", kFade); });
}

void VersusScene::openResults()
{
    mMenuMode = MenuMode::Results;
    mLastMouse = GetMousePosition();
    mMenu.clear();
    mMenuLayout = MenuLayout{};
    mMenuLayout.top = 120.0f;
    mMenuLayout.width = 140.0f;
    mMenu.addAction("Rematch", [this]() { restart(); });
    mMenu.addAction("Change sides", [this]() { changeSides(); });
    mMenu.addAction("Back to title", [this]() { switchTo("title", kFade); });
}

void VersusScene::closeMenu()
{
    mMenuMode = MenuMode::None;
    mCommands.close();
    onResume(); // The button that closed the menu shouldn't also attack
}

void VersusScene::onFixedUpdate(double)
{
    if (!mMatch || mMenuMode == MenuMode::Pause)
    {
        return;
    }
    ++mTicks;
    bool fighting = mMatch->getPhase() == Phase::Fighting;
    std::vector<InputFrame> inputs(mSetup.players);
    for (int player = 0; player < mSetup.players; ++player)
    {
        mInputs[player]->sampleTick();
        if (fighting)
        {
            mInputs[player]->markFighting();
            inputs[player] = mInputs[player]->getCurrent();
        }
    }
    mMatch->tick(inputs);
    mCues.watch(mMatch->getArena());
    mSounds.play(mCues.take());
    mSounds.playMusicFor(MusicMood::Battle);

    Phase phase = mMatch->getPhase();
    if (phase == mSeenPhase)
    {
        return;
    }
    mSeenPhase = phase;
    if (phase == Phase::RoundIntro)
    {
        mSounds.play("round_start");
    }
    else if (phase == Phase::Fighting)
    {
        mSounds.play("fight");
    }
    else if (phase == Phase::RoundOver)
    {
        mSounds.play("ko");
    }
    else if (phase == Phase::MatchOver)
    {
        mSounds.play("victory");
        openResults();
    }
}

void VersusScene::onUpdate(double, double)
{
    ++mUiTick;
    if (!mMatch)
    {
        if (menuInput().confirm || menuInput().back || startPressed())
        {
            switchTo("title", kFade);
        }
        return;
    }
    if (mMenuMode == MenuMode::Results)
    {
        mMenu.update(menuInput());
        handleMenuMouse(mMenu, mMenuLayout, mCanvas, mLastMouse, mInputs[0]->getTouch());
        mSounds.playMenu(mMenu);
        return;
    }
    bool lost = false;
    for (int player = 0; player < mSetup.players; ++player)
    {
        lost = mInputs[player]->takeGamepadLost() || lost;
    }
    if (lost)
    {
        openPause("Controller disconnected");
        return;
    }
    if (mMenuMode == MenuMode::Pause && mCommands.isOpen())
    {
        MenuInput input = menuInput();
        if (startPressed() && !input.back)
        {
            closeMenu();
            return;
        }
        if (mMatch)
        {
            const PlayerInput& owner = *mInputs[mPausedBy];
            const Fighter& fighter = mMatch->getArena().getFighter(mPausedBy);
            if (!mCommands.update(buildCommandRows(mPlayerData, fighter.getCommandMoves(), owner.getBindings(), owner.getPadStyle()), input,
                                  mInputs[0]->getTouch(), mCanvas))
            {
                mSounds.play("menu_back");
            }
        }
        return;
    }
    if (mMenuMode == MenuMode::Pause)
    {
        MenuInput input = menuInput();
        if (startPressed() || input.back || IsMouseButtonPressed(MOUSE_BUTTON_RIGHT))
        {
            mSounds.play("menu_back");
            closeMenu();
            return;
        }
        mMenu.update(input);
        handleMenuMouse(mMenu, mMenuLayout, mCanvas, mLastMouse, mInputs[0]->getTouch());
        mSounds.playMenu(mMenu);
        return;
    }
    int presser = startPresser();
    if (presser >= 0)
    {
        mPausedBy = presser;
        openPause("");
    }
}

void VersusScene::onRenderOffscreen()
{
    mCanvas.begin();
    if (mMatch)
    {
        drawVersusWorld(*mMatch, (int)mTicks);
        drawVersusHud(*mMatch, (int)mTicks);
        drawVersusText(*mMatch);
    }
    else
    {
        ClearBackground(Color{ 20, 14, 34, 255 });
        drawShadowText("Couldn't load Lampsilis:", 8, 8, kHudWarning);
        drawShadowTextWrapped(mLoadError, 8, 22, PixelCanvas::WIDTH - 16, kHudWarning);
    }
    if (mMenuMode == MenuMode::Pause && mCommands.isOpen())
    {
        mCommands.draw(mInputs[mPausedBy]->getPadStyle());
    }
    else if (mMenuMode == MenuMode::Pause)
    {
        DrawRectangle(0, 0, PixelCanvas::WIDTH, PixelCanvas::HEIGHT, Fade(Color{ 8, 4, 20, 255 }, 0.6f));
        drawMenu(mMenu, "PAUSED", mMenuLayout, mUiTick);
        if (mPauseReason[0] != '\0')
        {
            drawShadowTextCentred(mPauseReason, 40, kHudWarning);
        }
    }
    else if (mMenuMode == MenuMode::Results)
    {
        drawMenu(mMenu, "MATCH OVER", mMenuLayout, mUiTick);
    }
    mCanvas.end();
}

void VersusScene::onDraw2D()
{
    mCanvas.present();
}
