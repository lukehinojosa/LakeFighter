#include "StageScene.h"

#include <algorithm>
#include <cmath>

#include <raylib.h>

#include <core/Config.h>
#include <engine/SceneManager.h>

#include "../ui/Hud.h"
#include "../ui/LakeBackdrop.h"

namespace
{
    const char* const kStageFiles[] = { "stages/stage1.yaml", "stages/stage2.yaml", "stages/stage3.yaml" };
    const int kHintFrames = 270; // How long each of a screen's hints stays up
    const Color kDim{ 8, 4, 20, 255 };

    using Phase = StageDirector::Phase;

    void dimScreen(float amount)
    {
        DrawRectangle(0, 0, PixelCanvas::WIDTH, PixelCanvas::HEIGHT, Fade(kDim, amount));
    }
}

void StageScene::onLoad()
{
    loadData();
}

void StageScene::loadData()
{
    CharacterData player;
    std::vector<StageData> stages;
    std::map<std::string, CharacterData> enemies;
    std::string error = loadCharacterFile(core::Config::findFile("characters/lampsilis.yaml"), player);
    for (const char* file : kStageFiles)
    {
        if (!error.empty())
        {
            break;
        }
        StageData stage;
        error = loadStageFile(core::Config::findFile(file), stage);
        stages.push_back(std::move(stage));
    }
    auto loadEnemy = [&](const std::string& name) {
        if (error.empty() && !name.empty() && enemies.find(name) == enemies.end())
        {
            error = loadCharacterFile(core::Config::findFile("characters/" + name + ".yaml"), enemies[name]);
        }
    };
    for (const StageData& stage : stages)
    {
        loadEnemy(stage.juvenile);
        for (const ScreenData& screen : stage.screens)
        {
            for (const std::string& name : screen.enemies)
            {
                loadEnemy(name);
            }
        }
    }
    if (!error.empty())
    {
        mLoadError = error;
        return;
    }

    mLoadError.clear();
    mDirector.reset(); // It points into the old data
    mPlayerData = std::move(player);
    mStages = std::move(stages);
    mEnemyData = std::move(enemies);
    std::map<std::string, const CharacterData*> lookup;
    for (const auto& entry : mEnemyData)
    {
        lookup[entry.first] = &entry.second;
    }
    mDirector = std::make_unique<StageDirector>(mPlayerData, mStages, lookup, (unsigned)GetRandomValue(1, 1 << 30));
}

void StageScene::onEnter()
{
    mInput.takeGamepadLost();
    restart();
}

void StageScene::onResume()
{
    mInput.resetTicks();
}

void StageScene::restart()
{
    if (mDirector)
    {
        mDirector->start();
        mPopup.reset(mDirector->getEncounter());
    }
    mInput.resetTicks();
    mTicks = 0;
    mMenuMode = MenuMode::None;
}

void StageScene::onFixedUpdate(double)
{
    if (!mDirector || mMenuMode == MenuMode::Pause)
    {
        return;
    }
    mInput.sampleTick();
    ++mTicks;
    Phase before = mDirector->getPhase();
    bool inControl = mMenuMode == MenuMode::None && (before == Phase::Fighting || before == Phase::Moving);
    mDirector->tick(inControl ? mInput.getCurrent() : InputFrame{});
    mPopup.tick(mDirector->getEncounter());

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

void StageScene::openMenu(MenuMode mode, float top)
{
    mMenuMode = mode;
    mLastMouse = GetMousePosition();
    mMenu.clear();
    mMenuLayout = MenuLayout{};
    mMenuLayout.top = top;
    mMenuLayout.width = 140.0f;
}

void StageScene::openPause(const std::string& reason)
{
    openMenu(MenuMode::Pause, 60.0f);
    mPauseReason = reason;
    mMenu.addAction("Resume", [this]() { closeMenu(); });
    mMenu.addAction("Restart run", [this]() { restart(); });
    mMenu.addAction("Back to title", [this]() { switchTo("title", engine::SceneTransition::fade(0.6f)); });
#ifndef __EMSCRIPTEN__
    mMenu.addAction("Quit", [this]() { requestQuit(); });
#endif
}

void StageScene::closeMenu()
{
    mMenuMode = MenuMode::None;
    mInput.resetTicks(); // The button that closed the menu shouldn't also attack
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
    openMenu(MenuMode::Results, 112.0f);
    mMenu.addAction("Play again", [this]() { restart(); });
    mMenu.addAction("Back to title", [this]() { switchTo("title", engine::SceneTransition::fade(0.6f)); });
}

void StageScene::onUpdate(double, double)
{
    ++mUiTick;
    if (!mDirector)
    {
        if (mInput.getMenuInput().confirm || mInput.getMenuInput().back || mInput.pressedThisFrame(Button::Start))
        {
            switchTo("title", engine::SceneTransition::fade(0.6f));
        }
        return;
    }
    if (mMenuMode == MenuMode::Results || mMenuMode == MenuMode::Continue)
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
    if (mMenuMode == MenuMode::Pause)
    {
        const MenuInput& input = mInput.getMenuInput();
        if (mInput.pressedThisFrame(Button::Start) || input.back || IsMouseButtonPressed(MOUSE_BUTTON_RIGHT))
        {
            closeMenu();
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
    if (mDirector->getPhase() == Phase::StageClear && mInput.getMenuInput().confirm)
    {
        mDirector->advance();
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

void StageScene::drawWorld() const
{
    float cameraX = mDirector ? mDirector->getCameraX() : 0.0f;
    LakeBackdrop::draw(std::round(cameraX), (float)getTime());
    if (!mDirector)
    {
        return;
    }
    drawEncounter(mDirector->getEncounter(), cameraX, (int)mTicks, mUiTick, mShowBoxes, mDirector->getPhase() == Phase::Fighting);
    mPopup.draw(cameraX);
}

void StageScene::drawHud() const
{
    if (!mDirector)
    {
        drawShadowText("Couldn't load the stages:", 8, 8, kHudWarning);
        drawShadowText(mLoadError, 8, 22, kHudWarning);
        return;
    }
    drawEncounterHud(mDirector->getEncounter(), mDirector->getScore(), (int)mTicks);

    // Where the run is, and the continues left as small shells
    int right = PixelCanvas::WIDTH - 8;
    std::string where = TextFormat("STAGE %d-%d", mDirector->getStageIndex() + 1, mDirector->getScreenIndex() + 1);
    drawShadowText(where, right - MeasureText(where.c_str(), 10), PixelCanvas::HEIGHT - 14, kHudText);
    for (int shell = 0; shell < mDirector->getContinuesLeft(); ++shell)
    {
        int x = right - 4 - shell * 9;
        int y = PixelCanvas::HEIGHT - 22;
        DrawEllipse(x + 1, y + 1, 3.5f, 2.5f, kHudShadow);
        DrawEllipse(x, y, 3.5f, 2.5f, Color{ 178, 150, 72, 255 });
    }
}

void StageScene::drawHints() const
{
    const std::vector<std::string>& hints = mDirector->getScreen().hints;
    int frame = mDirector->getScreenFrames();
    int index = frame / kHintFrames;
    if (index >= (int)hints.size())
    {
        return;
    }
    int within = frame % kHintFrames;
    float alpha = std::min({ 1.0f, within / 20.0f, (kHintFrames - within) / 20.0f });
    drawShadowTextCentred(hints[index], 46, Fade(kHudText, alpha));
}

void StageScene::drawStageCard() const
{
    int frame = mDirector->getPhaseFrames();
    float alpha = std::min({ 1.0f, frame / 15.0f, (StageDirector::INTRO_FRAMES - frame) / 15.0f });
    DrawRectangle(0, 66, PixelCanvas::WIDTH, 42, Fade(kDim, 0.6f * alpha));
    drawShadowTextCentred(TextFormat("STAGE %d", mDirector->getStageIndex() + 1), 72, Fade(kHudHighlight, alpha), 20);
    drawShadowTextCentred(mDirector->getStage().name, 94, Fade(kHudText, alpha));
}

void StageScene::drawGoArrow() const
{
    if ((mUiTick / 20) % 3 == 2)
    {
        return;
    }
    int x = PixelCanvas::WIDTH - 52;
    int y = 82;
    drawShadowText("GO", x, y, kHudHighlight, 20);
    Vector2 tip{ (float)x + 40.0f, (float)y + 9.0f };
    DrawTriangle({ tip.x - 10.0f + 1, tip.y - 8.0f + 1 }, { tip.x - 10.0f + 1, tip.y + 8.0f + 1 }, { tip.x + 1, tip.y + 1 }, kHudShadow);
    DrawTriangle({ tip.x - 10.0f, tip.y - 8.0f }, { tip.x - 10.0f, tip.y + 8.0f }, tip, kHudHighlight);
}

void StageScene::drawTally() const
{
    const StageTally& tally = mDirector->getTally();
    int frame = mDirector->getPhaseFrames();
    dimScreen(std::min(0.6f, frame / 30.0f));
    drawShadowTextCentred("STAGE CLEAR", 36, kHudHighlight, 20);

    // The lines arrive one at a time
    struct Line
    {
        const char* label;
        int value;
    };
    std::vector<Line> lines = { { "Collected", tally.collected },     { "Reattached", tally.reattached },
                                { "Stage score", tally.stageScore },  { "Health bonus", tally.healthBonus },
                                { "No reattaches", tally.cleanBonus }, { "Total score", mDirector->getScore() } };
    int shown = std::min((int)lines.size(), frame / 10);
    for (int index = 0; index < shown; ++index)
    {
        int y = 66 + index * 13 + (index == (int)lines.size() - 1 ? 4 : 0);
        Color color = index == (int)lines.size() - 1 ? kHudHighlight : kHudText;
        drawShadowText(lines[index].label, 116, y, color);
        std::string value = std::to_string(lines[index].value);
        drawShadowText(value, 268 - MeasureText(value.c_str(), 10), y, color);
    }
    if (frame >= StageDirector::TALLY_FRAMES)
    {
        bool last = mDirector->getStageIndex() + 1 >= mDirector->getStageCount();
        drawCentredLabel(confirmLabel(mInput.getPadStyle()) + (last ? ": finish" : ": next stage"), PixelCanvas::HEIGHT - 14, kHudText);
    }
}

void StageScene::drawOverlay() const
{
    if (!mDirector)
    {
        drawCentredLabel(confirmLabel(mInput.getPadStyle()) + ": back to title", PixelCanvas::HEIGHT - 14, kHudText);
        return;
    }
    PadStyle style = mInput.getPadStyle();
    Phase phase = mDirector->getPhase();
    switch (phase)
    {
    case Phase::Intro:
        drawStageCard();
        break;
    case Phase::Fighting:
        drawHints();
        break;
    case Phase::Moving:
        drawGoArrow();
        break;
    case Phase::Defeated:
        drawShadowTextCentred("KNOCKED OUT", 70, kHudWarning, 20);
        break;
    case Phase::Continue:
        dimScreen(0.55f);
        drawShadowTextCentred("CONTINUE?", 30, kHudWarning, 20);
        drawShadowTextCentred(std::to_string(mDirector->getContinueSeconds()), 56, kHudHighlight, 40);
        drawShadowTextCentred(TextFormat("Continues left: %d    Score %d", mDirector->getContinuesLeft(), mDirector->getScore()), 100, kHudText);
        break;
    case Phase::StageClear:
        drawTally();
        break;
    case Phase::GameOver:
    case Phase::Complete:
    {
        dimScreen(0.6f);
        bool won = phase == Phase::Complete;
        drawShadowTextCentred(won ? "SHORE DEFENDED" : "GAME OVER", 36, won ? kHudHighlight : kHudWarning, 20);
        drawShadowTextCentred(TextFormat("Final score %d", mDirector->getScore()), 66, kHudText);
        drawShadowTextCentred(TextFormat("Zebra mussels collected: %d", mDirector->getTotalCollected()), 80, kHudText);
        break;
    }
    }

    if (mMenuMode == MenuMode::Continue || mMenuMode == MenuMode::Results)
    {
        drawMenu(mMenu, "", mMenuLayout, mUiTick);
        drawCentredLabel(confirmLabel(style) + ": select", PixelCanvas::HEIGHT - 14, kHudText);
    }
    else if (mMenuMode == MenuMode::Pause)
    {
        dimScreen(0.55f);
        drawMenu(mMenu, "PAUSED", mMenuLayout, mUiTick);
        if (!mPauseReason.empty())
        {
            drawShadowTextCentred(mPauseReason, (int)mMenuLayout.top - 14, Color{ 255, 170, 110, 255 });
        }
        std::string resume = style == PadStyle::Keyboard ? "Esc" : backLabel(style) + " or " + startLabel(style);
        drawCentredLabel(confirmLabel(style) + ": select   " + resume + ": resume", PixelCanvas::HEIGHT - 14, kHudText);
    }
}
