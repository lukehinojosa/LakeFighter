#include "VersusScene.h"

#include <algorithm>
#include <cmath>
#include <string>

#include <raylib.h>

#include <core/Config.h>
#include <engine/SceneManager.h>

#include "../ui/FighterView.h"
#include "../ui/Hud.h"
#include "../ui/LakeBackdrop.h"

namespace
{
    using Phase = VersusMatch::Phase;
    const engine::SceneTransition kFade = engine::SceneTransition::fade(0.6f);
}

void VersusScene::onLoad()
{
    mLoadError = loadCharacterFile(core::Config::findFile("characters/lampsilis.yaml"), mPlayerData);
    if (mLoadError.empty())
    {
        mMatch = std::make_unique<VersusMatch>(mPlayerData, mPlayerData);
    }
}

void VersusScene::onEnter()
{
    mInput.takeGamepadLost();
    mSecondInput.takeGamepadLost();
    restart();
}

void VersusScene::onResume()
{
    mInput.resetTicks();
    mSecondInput.resetTicks();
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
    mInput.resetTicks();
    mSecondInput.resetTicks();
    mTicks = 0;
    mMenuMode = MenuMode::None;
}

MenuInput VersusScene::menuInput() const
{
    MenuInput input = mInput.getMenuInput();
    const MenuInput& second = mSecondInput.getMenuInput();
    input.up = input.up || second.up;
    input.down = input.down || second.down;
    input.left = input.left || second.left;
    input.right = input.right || second.right;
    input.confirm = input.confirm || second.confirm;
    input.back = input.back || second.back;
    return input;
}

bool VersusScene::startPressed() const
{
    return mInput.pressedThisFrame(Button::Start) || mSecondInput.pressedThisFrame(Button::Start);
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
    mMenu.addAction("Restart match", [this]() { restart(); });
    mMenu.addAction("Change sides", [this]() { switchTo("multiplayer", kFade); });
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
    mMenu.addAction("Change sides", [this]() { switchTo("multiplayer", kFade); });
    mMenu.addAction("Back to title", [this]() { switchTo("title", kFade); });
}

void VersusScene::closeMenu()
{
    mMenuMode = MenuMode::None;
    mInput.resetTicks(); // The button that closed the menu shouldn't also attack
    mSecondInput.resetTicks();
}

void VersusScene::onFixedUpdate(double)
{
    if (!mMatch || mMenuMode == MenuMode::Pause)
    {
        return;
    }
    mInput.sampleTick();
    mSecondInput.sampleTick();
    ++mTicks;
    bool fighting = mMatch->getPhase() == Phase::Fighting;
    if (fighting)
    {
        mInput.markFighting();
        mSecondInput.markFighting();
    }
    mMatch->tick(fighting ? mInput.getCurrent() : InputFrame{}, fighting ? mSecondInput.getCurrent() : InputFrame{});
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
        handleMenuMouse(mMenu, mMenuLayout, mCanvas, mLastMouse, mInput.getTouch());
        mSounds.playMenu(mMenu);
        return;
    }
    if (mInput.takeGamepadLost() || mSecondInput.takeGamepadLost())
    {
        openPause("Controller disconnected");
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
        handleMenuMouse(mMenu, mMenuLayout, mCanvas, mLastMouse, mInput.getTouch());
        mSounds.playMenu(mMenu);
        return;
    }
    if (startPressed())
    {
        openPause("");
    }
}

void VersusScene::onRenderOffscreen()
{
    mCanvas.begin();
    drawWorld();
    if (mMatch)
    {
        drawHud();
        drawRoundText();
    }
    else
    {
        drawShadowText("Couldn't load Lampsilis:", 8, 8, kHudWarning);
        drawShadowTextWrapped(mLoadError, 8, 22, PixelCanvas::WIDTH - 16, kHudWarning);
    }
    if (mMenuMode == MenuMode::Pause)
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

void VersusScene::drawWorld() const
{
    float stageWidth = mMatch ? mMatch->getArena().getSettings().stageWidth : 1536.0f;
    float focus = stageWidth / 2;
    if (mMatch)
    {
        focus = (mMatch->getArena().getFighter(0).getX() + mMatch->getArena().getFighter(1).getX()) / 2;
    }
    StageView view = StageView::follow(focus, stageWidth, PixelCanvas::WIDTH);
    LakeBackdrop::draw(view.cameraX, (float)getTime());
    if (!mMatch)
    {
        return;
    }
    const Arena& arena = mMatch->getArena();
    int freeze = arena.getSuperFreeze();
    if (freeze > 0)
    {
        DrawRectangle(0, 0, PixelCanvas::WIDTH, PixelCanvas::HEIGHT, Fade(Color{ 10, 6, 30, 255 }, 0.55f));
    }
    int hitstop = arena.getHitstop();
    for (int player = 1; player >= 0; --player)
    {
        const Fighter& fighter = arena.getFighter(player);
        FighterState state = fighter.getState();
        bool reacting = state == FighterState::Hitstun || state == FighterState::Blockstun || state == FighterState::AirHit;
        float shake = (hitstop > 0 && reacting) ? ((hitstop % 2 == 0) ? 1.0f : -1.0f) : 0.0f;
        drawFighter(fighter, view, playerLook(player), shake);
    }
    for (const Arena::Projectile& projectile : arena.getProjectiles())
    {
        drawProjectile(projectile, view, (int)mTicks);
    }
    if (freeze > 0)
    {
        drawLureFlash(arena.getFighter(arena.getFreezeOwner()), view, (int)mTicks);
    }
    for (int player = 0; player < 2; ++player)
    {
        drawPlayerTag(arena.getFighter(player), view, player);
    }
}

void VersusScene::drawHud() const
{
    // Health bars facing each other across the top, round wins under them, and the timer between
    const Arena& arena = mMatch->getArena();
    const float barWidth = 160.0f;
    const float meterWidth = 72.0f;
    float rightX = PixelCanvas::WIDTH - 8.0f - barWidth;
    for (int player = 0; player < 2; ++player)
    {
        const Fighter& fighter = arena.getFighter(player);
        bool left = player == 0;
        drawHealthBar(left ? 8.0f : rightX, 6.0f, barWidth, (float)fighter.getHealth() / fighter.getMaxHealth(), left, left ? "P1" : "P2");
        float meterX = left ? 8.0f : PixelCanvas::WIDTH - 8.0f - meterWidth;
        drawMeterBar(meterX, PixelCanvas::HEIGHT - 8.0f, meterWidth, fighter.getMeter(), !left, (int)mTicks);
        for (int round = 0; round < VersusMatch::ROUNDS_TO_WIN; ++round)
        {
            int pip = left ? 8 + (int)barWidth - 6 - round * 9 : (int)rightX + round * 9;
            DrawRectangle(pip - 1, 16, 8, 6, kHudShadow);
            DrawRectangle(pip, 17, 6, 4, round < mMatch->getWins(player) ? playerColor(player) : Color{ 70, 60, 90, 255 });
        }
    }
    int seconds = mMatch->getSecondsLeft();
    drawShadowTextCentred(std::to_string(seconds), 4, seconds <= 10 ? kHudWarning : kHudText, 20);
}

void VersusScene::drawRoundText() const
{
    int frame = mMatch->getPhaseFrames();
    Phase phase = mMatch->getPhase();
    if (phase == Phase::RoundIntro)
    {
        int need = VersusMatch::ROUNDS_TO_WIN - 1;
        bool final = mMatch->getWins(0) == need && mMatch->getWins(1) == need;
        if (frame < VersusMatch::ROUND_INTRO_FRAMES - 30)
        {
            drawShadowTextCentred(final ? "FINAL ROUND" : TextFormat("ROUND %d", mMatch->getRound()), 76, kHudHighlight, 20);
        }
        else
        {
            drawShadowTextCentred("FIGHT!", 76, kHudWarning, 20);
        }
        return;
    }
    if (phase == Phase::Fighting && frame < 30)
    {
        drawShadowTextCentred("FIGHT!", 76, Fade(kHudWarning, 1.0f - frame / 30.0f), 20);
        return;
    }
    if (phase == Phase::RoundOver || phase == Phase::MatchOver)
    {
        int winner = phase == Phase::MatchOver ? mMatch->getMatchWinner() : mMatch->getRoundWinner();
        const char* top = mMatch->wasTimeUp() ? "TIME" : "K.O.";
        if (phase == Phase::RoundOver)
        {
            drawShadowTextCentred(top, 64, kHudWarning, 20);
        }
        if (winner == VersusMatch::DRAW)
        {
            drawShadowTextCentred("DRAW", 90, kHudText, 20);
        }
        else
        {
            const char* line = phase == Phase::MatchOver ? (winner == 0 ? "P1 WINS THE MATCH" : "P2 WINS THE MATCH") : (winner == 0 ? "P1 WINS" : "P2 WINS");
            drawShadowTextCentred(line, phase == Phase::MatchOver ? 76 : 90, playerColor(winner), 20);
        }
    }
}
