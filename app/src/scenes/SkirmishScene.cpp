#include "SkirmishScene.h"

#include <algorithm>
#include <cmath>

#include <raylib.h>

#include <core/Config.h>
#include <engine/SceneManager.h>

#include "../ui/FighterView.h"
#include "../ui/Hud.h"
#include "../ui/LakeBackdrop.h"

namespace
{
    const FighterLook kPlayerLook{ Color{ 178, 150, 72, 255 }, Color{ 70, 105, 45, 255 }, false };
    const FighterLook kStrikerLook{ Color{ 214, 196, 150, 255 }, Color{ 80, 60, 40, 255 }, true };
    const Color kText{ 255, 240, 214, 255 };
    const Color kShadow{ 20, 14, 34, 255 };
    const Color kHighlight{ 255, 200, 90, 255 };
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

    void text(const std::string& line, int x, int y, Color color)
    {
        DrawText(line.c_str(), x + 1, y + 1, 10, kShadow);
        DrawText(line.c_str(), x, y, 10, color);
    }

    void centredText(const std::string& line, int y, Color color, int size = 10)
    {
        int x = (PixelCanvas::WIDTH - MeasureText(line.c_str(), size)) / 2;
        DrawText(line.c_str(), x + 1, y + 1, size, kShadow);
        DrawText(line.c_str(), x, y, size, color);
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
    mInput.resetTicks();
    mTicks = 0;
    mPhase = Phase::Fighting;
    mPhaseFrames = 0;
    mResultsShown = false;
    mPaused = false;
    mCollectsSeen = 0;
    mPopupFrames = 0;
    mLastScore = 0;
}

void SkirmishScene::onFixedUpdate(double)
{
    if (mPaused || mResultsShown || !mEncounter)
    {
        return;
    }
    mInput.sampleTick();
    ++mTicks;
    if (mPopupFrames > 0)
    {
        --mPopupFrames;
    }

    mEncounter->tick(mPhase == Phase::Fighting ? mInput.getCurrent() : InputFrame{});
    if (mEncounter->getCollectEvents() != mCollectsSeen)
    {
        mCollectsSeen = mEncounter->getCollectEvents();
        mPopupScore = mEncounter->getScore() - mLastScore;
        mPopupX = mEncounter->getLastCollectX();
        mPopupFrames = 50;
    }
    mLastScore = mEncounter->getScore();

    if (mPhase == Phase::Fighting)
    {
        if (mEncounter->isPlayerDefeated())
        {
            mPhase = Phase::Defeated;
            mPhaseFrames = 0;
        }
        else if (mEncounter->isCleared())
        {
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
    mPaused = true;
    mPauseReason = reason;
    mMenu.clear();
    mMenuLayout = MenuLayout{};
    mMenuLayout.top = 60.0f;
    mMenuLayout.width = 140.0f;
    mMenu.addAction("Resume", [this]() { closePause(); });
    mMenu.addAction("Restart", [this]() { restart(); });
    mMenu.addAction("Back to title", [this]() { switchTo("title", engine::SceneTransition::fade(0.6f)); });
#ifndef __EMSCRIPTEN__
    mMenu.addAction("Quit", [this]() { requestQuit(); });
#endif
}

void SkirmishScene::closePause()
{
    mPaused = false;
    mInput.resetTicks(); // The button that closed the menu shouldn't also attack
}

void SkirmishScene::showResults()
{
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
        handleMenuMouse(mMenu, mMenuLayout, mCanvas, mLastMouse);
        return;
    }
    if (mInput.takeGamepadLost())
    {
        openPause("Controller disconnected");
        return;
    }
    if (mPaused)
    {
        const MenuInput& input = mInput.getMenuInput();
        if ((mInput.pressedThisFrame(Button::Start) && !input.back) || input.back || IsMouseButtonPressed(MOUSE_BUTTON_RIGHT))
        {
            closePause();
            return;
        }
        mMenu.update(input);
        handleMenuMouse(mMenu, mMenuLayout, mCanvas, mLastMouse);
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
    StageView view;
    view.cameraX = mEncounter ? std::round(mEncounter->getSettings().left) : 576.0f;
    LakeBackdrop::draw(view.cameraX, (float)getTime());
    if (!mEncounter)
    {
        return;
    }
    const Arena& arena = mEncounter->getArena();
    int freeze = arena.getSuperFreeze();
    if (freeze > 0)
    {
        DrawRectangle(0, 0, PixelCanvas::WIDTH, PixelCanvas::HEIGHT, Fade(Color{ 10, 6, 30, 255 }, 0.55f));
    }

    // Bodies on the ground first, then standing enemies, then the player on top
    int hitstop = arena.getHitstop();
    auto draw = [&](int slot) {
        const Fighter& fighter = arena.getFighter(slot);
        FighterState state = fighter.getState();
        bool reacting = state == FighterState::Hitstun || state == FighterState::Blockstun || state == FighterState::AirHit;
        float shake = (hitstop > 0 && reacting) ? ((hitstop % 2 == 0) ? 1.0f : -1.0f) : 0.0f;
        drawFighter(fighter, view, slot == Encounter::PLAYER ? kPlayerLook : kStrikerLook, shake);
        if (mShowBoxes)
        {
            drawFighterBoxes(fighter, view);
        }
    };
    for (int pass = 0; pass < 2; ++pass)
    {
        for (int slot = 1; slot < arena.getSlotCount(); ++slot)
        {
            if (arena.isActive(slot) && (arena.getFighter(slot).getState() == FighterState::Dazed) == (pass == 0))
            {
                draw(slot);
            }
        }
    }
    draw(Encounter::PLAYER);

    for (const Arena::Projectile& projectile : arena.getProjectiles())
    {
        drawProjectile(projectile, view, (int)mTicks);
    }
    if (freeze > 0)
    {
        drawLureFlash(arena.getFighter(arena.getFreezeOwner()), view, (int)mTicks);
    }
    drawEnemyMarkers();

    if (mPopupFrames > 0)
    {
        Vector2 at = view.toScreen(mPopupX, 40.0f + (50 - mPopupFrames) * 0.4f);
        std::string line = TextFormat("+%d", mPopupScore);
        float alpha = std::min(1.0f, mPopupFrames / 15.0f);
        int x = (int)at.x - MeasureText(line.c_str(), 10) / 2;
        DrawText(line.c_str(), x + 1, (int)at.y + 1, 10, Fade(kShadow, alpha));
        DrawText(line.c_str(), x, (int)at.y, 10, Fade(kHighlight, alpha));
    }
}

void SkirmishScene::drawEnemyMarkers() const
{
    const Arena& arena = mEncounter->getArena();
    StageView view;
    view.cameraX = std::round(mEncounter->getSettings().left);
    int collectable = mPhase == Phase::Fighting ? mEncounter->findCollectable() : -1;
    for (int slot = 1; slot < arena.getSlotCount(); ++slot)
    {
        if (!arena.isActive(slot))
        {
            continue;
        }
        const Fighter& enemy = arena.getFighter(slot);
        if (enemy.getState() == FighterState::Dazed)
        {
            // The reattach timer runs down under the body, turning red as it nears the end
            float left = (float)mEncounter->getReattachLeft(slot) / (float)mEncounter->getSettings().reattachFrames;
            Vector2 base = view.toScreen(enemy.getX(), 0.0f);
            int width = 28;
            int x = (int)base.x - width / 2;
            int y = (int)base.y + 6;
            DrawRectangle(x - 1, y - 1, width + 2, 4, kShadow);
            Color color = left > 0.5f ? Color{ 120, 220, 120, 255 } : (left > 0.25f ? Color{ 250, 200, 70, 255 } : Color{ 240, 90, 70, 255 });
            bool blink = left < 0.25f && (mUiTick / 8) % 2 == 0;
            DrawRectangle(x, y, (int)std::round(width * left), 2, blink ? RAYWHITE : color);

            Vector2 top = view.toScreen(enemy.getX(), 26.0f);
            if (slot == collectable)
            {
                const char* prompt = "COLLECT";
                int bob = (mUiTick / 10) % 2;
                text(prompt, (int)top.x - MeasureText(prompt, 10) / 2, (int)top.y - 6 - bob, kHighlight);
            }
            else
            {
                // Little stars circling a dazed head
                for (int star = 0; star < 3; ++star)
                {
                    float angle = (float)mUiTick * 0.08f + (float)star * 2.094f;
                    int sx = (int)std::round(top.x + std::cos(angle) * 9.0f);
                    int sy = (int)std::round(top.y + std::sin(angle) * 3.0f);
                    DrawRectangle(sx, sy, 2, 2, Color{ 255, 236, 140, 255 });
                }
            }
            continue;
        }
        if (enemy.isDefeated())
        {
            continue;
        }
        float ratio = (float)enemy.getHealth() / (float)enemy.getMaxHealth();
        Vector2 top = view.toScreen(enemy.getX(), enemy.getY() + 62.0f);
        int width = 24;
        int x = (int)top.x - width / 2;
        DrawRectangle(x - 1, (int)top.y - 1, width + 2, 4, kShadow);
        DrawRectangle(x, (int)top.y, width, 2, Color{ 120, 30, 30, 255 });
        DrawRectangle(x, (int)top.y, (int)std::round(width * ratio), 2, Color{ 250, 210, 70, 255 });
    }
}

void SkirmishScene::drawHud() const
{
    if (!mEncounter)
    {
        text("Couldn't load the fighters: " + mLoadError, 8, 8, Color{ 255, 130, 110, 255 });
        return;
    }
    const Fighter& player = mEncounter->getArena().getFighter(Encounter::PLAYER);
    drawHealthBar(8.0f, 6.0f, 168.0f, (float)player.getHealth() / player.getMaxHealth(), true, player.getData().name.c_str());
    drawMeterBar(8.0f, PixelCanvas::HEIGHT - 8.0f, 72.0f, player.getMeter(), false, (int)mTicks);

    // Collected count as a row of pips under a label, with the score beneath
    const EncounterSettings& settings = mEncounter->getSettings();
    int right = PixelCanvas::WIDTH - 8;
    std::string label = TextFormat("COLLECTED %d/%d", mEncounter->getCollected(), settings.quota);
    text(label, right - MeasureText(label.c_str(), 10), 5, kText);
    for (int pip = 0; pip < settings.quota; ++pip)
    {
        int x = right - (settings.quota - pip) * 9 + 2;
        bool done = pip < mEncounter->getCollected();
        DrawRectangle(x - 1, 17, 8, 6, kShadow);
        DrawRectangle(x, 18, 6, 4, done ? kHighlight : Color{ 70, 60, 90, 255 });
    }
    std::string score = TextFormat("SCORE %06d", mEncounter->getScore());
    text(score, right - MeasureText(score.c_str(), 10), 27, kText);
}

void SkirmishScene::drawOverlay() const
{
    if (mPhase == Phase::Cleared && !mResultsShown)
    {
        centredText("SHORE CLEAR", 70, kHighlight, 20);
    }
    if (mPhase == Phase::Defeated && !mResultsShown)
    {
        centredText("KNOCKED OUT", 70, Color{ 255, 130, 110, 255 }, 20);
    }

    PadStyle style = mInput.getPadStyle();
    if (mResultsShown)
    {
        DrawRectangle(0, 0, PixelCanvas::WIDTH, PixelCanvas::HEIGHT, Fade(Color{ 8, 4, 20, 255 }, 0.55f));
        bool cleared = mPhase == Phase::Cleared;
        centredText(cleared ? "SHORE CLEAR" : "KNOCKED OUT", 40, cleared ? kHighlight : Color{ 255, 130, 110, 255 }, 20);
        if (mEncounter)
        {
            centredText(TextFormat("Collected %d of %d    Score %d    Reattached %d", mEncounter->getCollected(), mEncounter->getSettings().quota,
                                   mEncounter->getScore(), mEncounter->getReattaches()),
                        64, kText);
        }
        drawMenu(mMenu, cleared ? "WELL DONE" : "TRY AGAIN?", mMenuLayout, mUiTick);
        drawCentredLabel(confirmLabel(style) + ": select", PixelCanvas::HEIGHT - 14, kText);
        return;
    }
    if (mPaused)
    {
        DrawRectangle(0, 0, PixelCanvas::WIDTH, PixelCanvas::HEIGHT, Fade(Color{ 8, 4, 20, 255 }, 0.55f));
        drawMenu(mMenu, "PAUSED", mMenuLayout, mUiTick);
        if (!mPauseReason.empty())
        {
            centredText(mPauseReason, (int)mMenuLayout.top - 14, Color{ 255, 170, 110, 255 });
        }
        std::string resume = style == PadStyle::Keyboard ? "Esc" : backLabel(style) + " or " + startLabel(style);
        drawCentredLabel(confirmLabel(style) + ": select   " + resume + ": resume", PixelCanvas::HEIGHT - 14, kText);
        return;
    }
    if (mTicks < 240 && mPhase == Phase::Fighting)
    {
        // A short reminder of the goal at the start
        float alpha = std::min(1.0f, (240 - mTicks) / 40.0f);
        const char* line = "Beat the zebra mussels, then attack over them to collect";
        int x = (PixelCanvas::WIDTH - MeasureText(line, 10)) / 2;
        DrawText(line, x + 1, 47, 10, Fade(kShadow, alpha));
        DrawText(line, x, 46, 10, Fade(kText, alpha));
    }
}
