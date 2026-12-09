#include "ArcadeView.h"

#include <algorithm>
#include <cctype>
#include <cmath>

#include <raylib.h>

#include "BossView.h"
#include "Hud.h"
#include "LakeBackdrop.h"
#include "MenuView.h"
#include "PixelCanvas.h"

namespace
{
    const int kHintFrames = 270; // How long each of a screen's hints stays up
    const Color kDim{ 8, 4, 20, 255 };

    using Phase = StageDirector::Phase;

    void dimScreen(float amount)
    {
        DrawRectangle(0, 0, PixelCanvas::WIDTH, PixelCanvas::HEIGHT, Fade(kDim, amount));
    }

    // A small striped zebra mussel shell, for the ending's count
    void drawMusselIcon(int x, int y)
    {
        DrawEllipse(x + 1, y + 1, 4.0f, 2.5f, kHudShadow);
        DrawEllipse(x, y, 4.0f, 2.5f, Color{ 214, 196, 150, 255 });
        DrawLine(x - 2, y - 2, x - 1, y + 2, Color{ 70, 52, 36, 255 });
        DrawLine(x + 1, y - 2, x + 2, y + 2, Color{ 70, 52, 36, 255 });
    }

    void drawDuelHud(const StageDirector& director, const ArcadeViewOptions& options);
    void drawRoundCard(const StageDirector& director, const ArcadeViewOptions& options);
    void drawRoundResult(const StageDirector& director, const ArcadeViewOptions& options);
    void drawHints(const StageDirector& director, const ArcadeViewOptions& options);
    void drawStageCard(const StageDirector& director, const ArcadeViewOptions& options);
    void drawGoArrow(const StageDirector& director, const ArcadeViewOptions& options);
    void drawTally(const StageDirector& director, const ArcadeViewOptions& options);
    void drawEnding(const StageDirector& director, const ArcadeViewOptions& options);

    void drawWorldPart(const StageDirector& director, const CollectPopup& popup, const ArcadeViewOptions& options)
    {
        float cameraX = director.getCameraX();
        LakeBackdrop::draw(std::round(cameraX), options.time);
        if (director.isBossStage())
        {
            const TransectBoss& boss = director.getBoss();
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
                LakeBackdrop::draw(std::round(cameraX), options.time);
            }
            drawBossBehind(boss, cameraX, options.uiTick);
            drawEncounter(director.getEncounter(), cameraX, (int)options.ticks, options.uiTick, options.showBoxes, false, false, bagged ? boss.getHeldSlot() : -1);
            drawBossHands(boss, cameraX, options.uiTick, options.showBoxes);
            if (shaking)
            {
                EndMode2D();
            }
            return;
        }
        drawEncounter(director.getEncounter(), cameraX, (int)options.ticks, options.uiTick, options.showBoxes, director.getPhase() == Phase::Fighting,
                      !director.isInDuel());
        popup.draw(cameraX);
    }

    void drawHudPart(const StageDirector& director, const ArcadeViewOptions& options)
    {
        if (director.isInDuel())
        {
            drawDuelHud(director, options);
            return;
        }
        std::string where = TextFormat("STAGE %d-%d", director.getStageIndex() + 1, director.getScreenIndex() + 1);
        if (director.isBossStage())
        {
            drawBossHud(director.getBoss(), director.getEncounter(), director.getScore(), (int)options.ticks);
            where = TextFormat("STAGE %d", director.getStageIndex() + 1);
        }
        else
        {
            drawEncounterHud(director.getEncounter(), director.getScore(), (int)options.ticks);
        }

        // Where the run is, and the continues left as small shells
        int right = PixelCanvas::WIDTH - 8;
        drawShadowText(where, right - MeasureText(where.c_str(), 10), PixelCanvas::HEIGHT - 14, kHudText);
        for (int shell = 0; shell < director.getContinuesLeft(); ++shell)
        {
            int x = right - 4 - shell * 9;
            int y = PixelCanvas::HEIGHT - 22;
            DrawEllipse(x + 1, y + 1, 3.5f, 2.5f, kHudShadow);
            DrawEllipse(x, y, 3.5f, 2.5f, Color{ 178, 150, 72, 255 });
        }
    }

    void drawDuelHud(const StageDirector& director, const ArcadeViewOptions& options)
    {
        // Health bars facing each other across the top, a row for each pair, round wins under them, and the timer between
        const Arena& arena = director.getEncounter().getArena();
        const std::vector<int>& rivals = director.getRivalSlots();
        bool two = (director.getPlayerCount() > 1);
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
            drawMeterBar(8.0f, meterY, meterWidth, player.getMeter(), false, (int)options.ticks);
            drawMeterBar(PixelCanvas::WIDTH - 8.0f - meterWidth, meterY, meterWidth, rival.getMeter(), true, (int)options.ticks);
        }
        for (int round = 0; round < director.getRoundsToWin(); ++round)
        {
            int playerPip = 8 + (int)barWidth - 6 - round * 9;
            int rivalPip = (int)rivalX + round * 9;
            Color off{ 70, 60, 90, 255 };
            DrawRectangle(playerPip - 1, 16, 8, 6, kHudShadow);
            DrawRectangle(playerPip, 17, 6, 4, round < director.getPlayerWins() ? kHudHighlight : off);
            DrawRectangle(rivalPip - 1, 16, 8, 6, kHudShadow);
            DrawRectangle(rivalPip, 17, 6, 4, round < director.getRivalWins() ? kHudHighlight : off);
        }
        int seconds = director.getRoundSecondsLeft();
        drawShadowTextCentred(std::to_string(seconds), 4, seconds <= 10 ? kHudWarning : kHudText, 20);
    }

    void drawRoundCard(const StageDirector& director, const ArcadeViewOptions&)
    {
        int frame = director.getPhaseFrames();
        int total = director.getRoundIntroFrames();
        int roundStart = total - StageDirector::ROUND_INTRO_FRAMES;
        if (frame < roundStart)
        {
            // The rival steps up before the first round
            float alpha = std::min({ 1.0f, frame / 15.0f, (roundStart - frame) / 15.0f });
            DrawRectangle(0, 62, PixelCanvas::WIDTH, 50, Fade(kHudShadow, 0.6f * alpha));
            drawShadowTextCentred((director.getPlayerCount() > 1) ? "RIVALS BLOCK THE SHORE" : "A RIVAL BLOCKS THE SHORE", 68, Fade(kHudText, alpha));
            std::string name = director.getEncounter().getArena().getFighter(director.getRivalSlot()).getData().name;
            std::transform(name.begin(), name.end(), name.begin(), [](unsigned char c) { return (char)std::toupper(c); });
            drawShadowTextCentred(name, 84, Fade(kHudWarning, alpha), 20);
            return;
        }
        int need = director.getRoundsToWin() - 1;
        bool final = director.getPlayerWins() == need && director.getRivalWins() == need && need > 0;
        if (frame < total - 30)
        {
            drawShadowTextCentred(final ? "FINAL ROUND" : TextFormat("ROUND %d", director.getRound()), 76, kHudHighlight, 20);
        }
        else
        {
            drawShadowTextCentred("FIGHT!", 76, kHudWarning, 20);
        }
    }

    void drawRoundResult(const StageDirector& director, const ArcadeViewOptions&)
    {
        int frame = director.getPhaseFrames();
        if (frame < 60)
        {
            drawShadowTextCentred(director.wasTimeUp() ? "TIME" : "K.O.", 76, kHudWarning, 20);
            return;
        }
        switch (director.getRoundResult())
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

    void drawHints(const StageDirector& director, const ArcadeViewOptions&)
    {
        const std::vector<std::string>* pHints = &director.getScreen().hints;
        int frame = director.getScreenFrames();
        if (director.isBossStage())
        {
            // Hints wait until the researcher has waded in, and in phase 2 until the banner has gone
            const TransectBoss& boss = director.getBoss();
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
        int y = director.isBossStage() ? 86 : ((director.getPlayerCount() > 1) ? 58 : 46); // Below the hovering hands, or the second health bar
        drawShadowTextCentred(hints[index], y, Fade(kHudText, alpha));
    }

    void drawStageCard(const StageDirector& director, const ArcadeViewOptions&)
    {
        int frame = director.getPhaseFrames();
        float alpha = std::min({ 1.0f, frame / 15.0f, (StageDirector::INTRO_FRAMES - frame) / 15.0f });
        DrawRectangle(0, 66, PixelCanvas::WIDTH, 42, Fade(kDim, 0.6f * alpha));
        drawShadowTextCentred(TextFormat("STAGE %d", director.getStageIndex() + 1), 72, Fade(kHudHighlight, alpha), 20);
        drawShadowTextCentred(director.getStage().name, 94, Fade(kHudText, alpha));
    }

    void drawGoArrow(const StageDirector&, const ArcadeViewOptions& options)
    {
        if ((options.uiTick / 20) % 3 == 2)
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

    void drawTally(const StageDirector& director, const ArcadeViewOptions& options)
    {
        const StageTally& tally = director.getTally();
        int frame = director.getPhaseFrames();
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
        lines.push_back({ "Total score", director.getScore() });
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
            bool last = director.getStageIndex() + 1 >= director.getStageCount();
            drawCentredLabel(options.advanceLabel + (last ? ": finish" : ": next stage"), PixelCanvas::HEIGHT - 14, kHudText);
        }
    }

    void drawEnding(const StageDirector& director, const ArcadeViewOptions&)
    {
        int frame = director.getPhaseFrames();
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
        int total = director.getTotalCollected();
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
            drawShadowTextCentred(TextFormat("Final score %d", director.getScore()), 140, kHudText);
        }
    }
}

void drawArcadeWorld(const StageDirector& director, const CollectPopup& popup, const ArcadeViewOptions& options)
{
    drawWorldPart(director, popup, options);
}

void drawArcadeHud(const StageDirector& director, const ArcadeViewOptions& options)
{
    drawHudPart(director, options);
}

void drawArcadePhase(const StageDirector& director, const ArcadeViewOptions& options)
{
    Phase phase = director.getPhase();
    switch (phase)
    {
    case Phase::Intro:
        drawStageCard(director, options);
        break;
    case Phase::Fighting:
        drawHints(director, options);
        break;
    case Phase::BossFight:
        if (director.getBoss().isChangingPhase())
        {
            drawShadowTextCentred("HERE COMES RUGGLES!", 70, kHudWarning, 20);
        }
        else
        {
            drawHints(director, options);
        }
        break;
    case Phase::BossDown:
        if (director.getPhaseFrames() > 30)
        {
            drawShadowTextCentred("THE RESEARCHER RETREATS", 70, kHudHighlight, 20);
        }
        break;
    case Phase::Moving:
        drawGoArrow(director, options);
        break;
    case Phase::RoundIntro:
        drawRoundCard(director, options);
        break;
    case Phase::Dueling:
        break;
    case Phase::RoundOver:
        drawRoundResult(director, options);
        break;
    case Phase::Defeated:
        drawShadowTextCentred("KNOCKED OUT", 70, kHudWarning, 20);
        break;
    case Phase::Continue:
        dimScreen(0.55f);
        drawShadowTextCentred("CONTINUE?", 30, kHudWarning, 20);
        drawShadowTextCentred(std::to_string(director.getContinueSeconds()), 56, kHudHighlight, 40);
        drawShadowTextCentred(TextFormat("Continues left: %d    Score %d", director.getContinuesLeft(), director.getScore()), 100, kHudText);
        break;
    case Phase::StageClear:
        drawTally(director, options);
        break;
    case Phase::GameOver:
        dimScreen(0.6f);
        drawShadowTextCentred("GAME OVER", 36, kHudWarning, 20);
        drawShadowTextCentred(TextFormat("Final score %d", director.getScore()), 66, kHudText);
        drawShadowTextCentred(TextFormat("Zebra mussels collected: %d", director.getTotalCollected()), 80, kHudText);
        break;
    case Phase::Complete:
        drawEnding(director, options);
        break;
    }
    if (director.getPhase() == Phase::Continue && !options.continueHint.empty())
    {
        drawCentredLabel(options.continueHint, 124, kHudText);
    }
}
