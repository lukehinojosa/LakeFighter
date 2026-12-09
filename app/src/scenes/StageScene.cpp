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

#include "../ui/BossView.h"
#include "../ui/Hud.h"
#include "../ui/LakeBackdrop.h"
#include "PartyScene.h"

namespace
{
    const int kHintFrames = 270; // How long each of a screen's hints stays up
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

    // A small striped zebra mussel shell, for the ending's count
    void drawMusselIcon(int x, int y)
    {
        DrawEllipse(x + 1, y + 1, 4.0f, 2.5f, kHudShadow);
        DrawEllipse(x, y, 4.0f, 2.5f, Color{ 214, 196, 150, 255 });
        DrawLine(x - 2, y - 2, x - 1, y + 2, Color{ 70, 52, 36, 255 });
        DrawLine(x + 1, y - 2, x + 2, y + 2, Color{ 70, 52, 36, 255 });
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
    for (const std::string& file : arcadeStageFiles())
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
        loadEnemy(stage.finale.rival);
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
        mCommandScroll = scrollCommandList(mCommandScroll, input, (int)mCommandRows.size());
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

void StageScene::drawWorld() const
{
    float cameraX = mDirector ? mDirector->getCameraX() : 0.0f;
    LakeBackdrop::draw(std::round(cameraX), (float)getTime());
    if (!mDirector)
    {
        return;
    }
    if (mDirector->isBossStage())
    {
        const TransectBoss& boss = mDirector->getBoss();
        bool bagged = boss.getHoldingHand() >= 0;
        float shakeX = boss.getShakeX();
        float shakeY = boss.getShakeY();
        bool shaking = shakeX != 0.0f || shakeY != 0.0f;
        if (shaking)
        {
            // Zoomed in a touch so the shaking never shows past the edge of the scene
            Camera2D camera{};
            camera.target = Vector2{ PixelCanvas::WIDTH / 2.0f, PixelCanvas::HEIGHT / 2.0f };
            camera.offset = Vector2{ camera.target.x + std::round(shakeX), camera.target.y + std::round(shakeY) };
            camera.zoom = 1.04f;
            BeginMode2D(camera);
            LakeBackdrop::draw(std::round(cameraX), (float)getTime());
        }
        drawBossBehind(boss, cameraX, mUiTick);
        drawEncounter(mDirector->getEncounter(), cameraX, (int)mTicks, mUiTick, mShowBoxes, false, false, bagged ? boss.getHeldSlot() : -1);
        drawBossHands(boss, cameraX, mUiTick, mShowBoxes);
        if (shaking)
        {
            EndMode2D();
        }
        return;
    }
    drawEncounter(mDirector->getEncounter(), cameraX, (int)mTicks, mUiTick, mShowBoxes, mDirector->getPhase() == Phase::Fighting,
                  !mDirector->isInDuel());
    mPopup.draw(cameraX);
}

void StageScene::drawHud() const
{
    if (!mDirector)
    {
        drawShadowText("Couldn't load the stages:", 8, 8, kHudWarning);
        drawShadowTextWrapped(mLoadError, 8, 22, PixelCanvas::WIDTH - 16, kHudWarning);
        return;
    }
    if (mDirector->isInDuel())
    {
        drawDuelHud();
        return;
    }
    std::string where = TextFormat("STAGE %d-%d", mDirector->getStageIndex() + 1, mDirector->getScreenIndex() + 1);
    if (mDirector->isBossStage())
    {
        drawBossHud(mDirector->getBoss(), mDirector->getEncounter(), mDirector->getScore(), (int)mTicks);
        where = TextFormat("STAGE %d", mDirector->getStageIndex() + 1);
    }
    else
    {
        drawEncounterHud(mDirector->getEncounter(), mDirector->getScore(), (int)mTicks);
    }

    // Where the run is, and the continues left as small shells
    int right = PixelCanvas::WIDTH - 8;
    drawShadowText(where, right - MeasureText(where.c_str(), 10), PixelCanvas::HEIGHT - 14, kHudText);
    for (int shell = 0; shell < mDirector->getContinuesLeft(); ++shell)
    {
        int x = right - 4 - shell * 9;
        int y = PixelCanvas::HEIGHT - 22;
        DrawEllipse(x + 1, y + 1, 3.5f, 2.5f, kHudShadow);
        DrawEllipse(x, y, 3.5f, 2.5f, Color{ 178, 150, 72, 255 });
    }
}

void StageScene::drawDuelHud() const
{
    // Health bars facing each other across the top, a row for each pair, round wins under them, and the timer between
    const Arena& arena = mDirector->getEncounter().getArena();
    const std::vector<int>& rivals = mDirector->getRivalSlots();
    bool two = twoPlayers();
    const float barWidth = 160.0f;
    float rivalX = PixelCanvas::WIDTH - 8.0f - barWidth;
    const float meterWidth = 72.0f;
    for (int row = 0; row < (int)rivals.size(); ++row)
    {
        const Fighter& player = arena.getFighter(row);
        const Fighter& rival = arena.getFighter(rivals[row]);
        float y = 6.0f + 24.0f * (float)row;
        std::string name = two ? std::string(row == 0 ? "P1 " : "P2 ") + player.getData().name : player.getData().name;
        drawHealthBar(8.0f, y, barWidth, (float)player.getHealth() / player.getMaxHealth(), true, name.c_str());
        drawHealthBar(rivalX, y, barWidth, (float)rival.getHealth() / rival.getMaxHealth(), false, rival.getData().name.c_str());
        float meterY = PixelCanvas::HEIGHT - 8.0f - 10.0f * (float)row;
        drawMeterBar(8.0f, meterY, meterWidth, player.getMeter(), false, (int)mTicks);
        drawMeterBar(PixelCanvas::WIDTH - 8.0f - meterWidth, meterY, meterWidth, rival.getMeter(), true, (int)mTicks);
    }
    for (int round = 0; round < mDirector->getRoundsToWin(); ++round)
    {
        int playerPip = 8 + (int)barWidth - 6 - round * 9;
        int rivalPip = (int)rivalX + round * 9;
        Color off{ 70, 60, 90, 255 };
        DrawRectangle(playerPip - 1, 16, 8, 6, kHudShadow);
        DrawRectangle(playerPip, 17, 6, 4, round < mDirector->getPlayerWins() ? kHudHighlight : off);
        DrawRectangle(rivalPip - 1, 16, 8, 6, kHudShadow);
        DrawRectangle(rivalPip, 17, 6, 4, round < mDirector->getRivalWins() ? kHudHighlight : off);
    }
    int seconds = mDirector->getRoundSecondsLeft();
    drawShadowTextCentred(std::to_string(seconds), 4, seconds <= 10 ? kHudWarning : kHudText, 20);
}

void StageScene::drawRoundCard() const
{
    int frame = mDirector->getPhaseFrames();
    int total = mDirector->getRoundIntroFrames();
    int roundStart = total - StageDirector::ROUND_INTRO_FRAMES;
    if (frame < roundStart)
    {
        // The rival steps up before the first round
        float alpha = std::min({ 1.0f, frame / 15.0f, (roundStart - frame) / 15.0f });
        DrawRectangle(0, 62, PixelCanvas::WIDTH, 50, Fade(kHudShadow, 0.6f * alpha));
        drawShadowTextCentred(twoPlayers() ? "RIVALS BLOCK THE SHORE" : "A RIVAL BLOCKS THE SHORE", 68, Fade(kHudText, alpha));
        std::string name = mDirector->getEncounter().getArena().getFighter(mDirector->getRivalSlot()).getData().name;
        std::transform(name.begin(), name.end(), name.begin(), [](unsigned char c) { return (char)std::toupper(c); });
        drawShadowTextCentred(name, 84, Fade(kHudWarning, alpha), 20);
        return;
    }
    int need = mDirector->getRoundsToWin() - 1;
    bool final = mDirector->getPlayerWins() == need && mDirector->getRivalWins() == need && need > 0;
    if (frame < total - 30)
    {
        drawShadowTextCentred(final ? "FINAL ROUND" : TextFormat("ROUND %d", mDirector->getRound()), 76, kHudHighlight, 20);
    }
    else
    {
        drawShadowTextCentred("FIGHT!", 76, kHudWarning, 20);
    }
}

void StageScene::drawRoundResult() const
{
    int frame = mDirector->getPhaseFrames();
    if (frame < 60)
    {
        drawShadowTextCentred(mDirector->wasTimeUp() ? "TIME" : "K.O.", 76, kHudWarning, 20);
        return;
    }
    switch (mDirector->getRoundResult())
    {
    case StageDirector::RoundResult::PlayerWon:
        drawShadowTextCentred("YOU WIN THE ROUND", 76, kHudHighlight, 20);
        break;
    case StageDirector::RoundResult::RivalWon:
        drawShadowTextCentred("DREISSENA TAKES IT", 76, kHudWarning, 20);
        break;
    default:
        drawShadowTextCentred("DRAW", 76, kHudText, 20);
        break;
    }
}

void StageScene::drawHints() const
{
    const std::vector<std::string>* pHints = &mDirector->getScreen().hints;
    int frame = mDirector->getScreenFrames();
    if (mDirector->isBossStage())
    {
        // Hints wait until the researcher has waded in, and in phase 2 until the banner has gone
        const TransectBoss& boss = mDirector->getBoss();
        frame -= boss.getData().wadeFrames;
        if (boss.getPhase() == 2)
        {
            pHints = &boss.getData().phase2Hints;
            frame = boss.getPhaseTicks() - boss.getData().phase2TransitionFrames;
        }
        if (frame < 0)
        {
            return;
        }
    }
    const std::vector<std::string>& hints = *pHints;
    int index = frame / kHintFrames;
    if (index >= (int)hints.size())
    {
        return;
    }
    int within = frame % kHintFrames;
    float alpha = std::min({ 1.0f, within / 20.0f, (kHintFrames - within) / 20.0f });
    int y = mDirector->isBossStage() ? 86 : (twoPlayers() ? 58 : 46); // Below the hovering hands, or the second health bar
    drawShadowTextCentred(hints[index], y, Fade(kHudText, alpha));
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
                                { "No reattaches", tally.cleanBonus }, { "Rival bonus", tally.rivalBonus } };
    if (tally.bossBonus > 0)
    {
        lines.push_back({ "Boss bonus", tally.bossBonus });
    }
    lines.push_back({ "Total score", mDirector->getScore() });
    int shown = std::min((int)lines.size(), frame / 10);
    for (int index = 0; index < shown; ++index)
    {
        int y = 60 + index * 12 + (index == (int)lines.size() - 1 ? 4 : 0);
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

void StageScene::drawEnding() const
{
    int frame = mDirector->getPhaseFrames();
    dimScreen(std::min(0.55f, frame / 40.0f));
    drawShadowTextCentred("SHORE DEFENDED", 18, kHudHighlight, 20);
    if (frame > 30)
    {
        drawShadowTextCentred("The researcher and Ruggles head back out to the boat.", 44, kHudText);
        drawShadowTextCentred("The Burlington shore is clear, for now.", 56, kHudText);
    }
    if (frame < 70)
    {
        return;
    }

    // The run's zebra mussels count up, with a shell for each
    int total = mDirector->getTotalCollected();
    int counted = std::min(total, (frame - 70) * std::max(1, total / 60 + 1) / 2);
    drawShadowTextCentred("Zebra mussels collected", 76, kHudText);
    drawShadowTextCentred(std::to_string(counted), 89, kHudHighlight, 20);
    const int perRow = 30;
    int shells = std::min(counted, perRow * 2);
    for (int shell = 0; shell < shells; ++shell)
    {
        int row = shell / perRow;
        int inRow = std::min(perRow, std::min(total, perRow * 2) - row * perRow);
        int x = PixelCanvas::WIDTH / 2 - (inRow - 1) * 5 + (shell % perRow) * 10;
        drawMusselIcon(x, 118 + row * 9);
    }
    if (counted >= total)
    {
        drawShadowTextCentred(TextFormat("Final score %d", mDirector->getScore()), 140, kHudText);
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
    case Phase::BossFight:
        if (mDirector->getBoss().isChangingPhase())
        {
            drawShadowTextCentred("HERE COMES RUGGLES!", 70, kHudWarning, 20);
        }
        else
        {
            drawHints();
        }
        break;
    case Phase::BossDown:
        if (mDirector->getPhaseFrames() > 30)
        {
            drawShadowTextCentred("THE RESEARCHER RETREATS", 70, kHudHighlight, 20);
        }
        break;
    case Phase::Moving:
        drawGoArrow();
        break;
    case Phase::RoundIntro:
        drawRoundCard();
        break;
    case Phase::Dueling:
        break;
    case Phase::RoundOver:
        drawRoundResult();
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
        dimScreen(0.6f);
        drawShadowTextCentred("GAME OVER", 36, kHudWarning, 20);
        drawShadowTextCentred(TextFormat("Final score %d", mDirector->getScore()), 66, kHudText);
        drawShadowTextCentred(TextFormat("Zebra mussels collected: %d", mDirector->getTotalCollected()), 80, kHudText);
        break;
    case Phase::Complete:
        drawEnding();
        break;
    }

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
