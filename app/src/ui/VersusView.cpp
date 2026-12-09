#include "VersusView.h"

#include <algorithm>
#include <cctype>
#include <cmath>

#include <raylib.h>

#include "FighterView.h"
#include "Hud.h"
#include "LakeBackdrop.h"
#include "PixelCanvas.h"

namespace
{
    using Phase = VersusMatch::Phase;

    std::string nameOf(const std::vector<std::string>& names, int player)
    {
        return player < (int)names.size() ? names[player] : std::string(TextFormat("P%d", player + 1));
    }

    // Who won, as a line: a player by name one on one, or a team two on two
    std::string winnerLine(const VersusMatch& match, int team, const std::vector<std::string>& names)
    {
        if (match.getPlayerCount() > 2)
        {
            return TextFormat("TEAM %d", team + 1);
        }
        for (int player = 0; player < match.getPlayerCount(); ++player)
        {
            if (match.getTeam(player) == team)
            {
                std::string name = nameOf(names, player);
                std::transform(name.begin(), name.end(), name.begin(), [](unsigned char c) { return (char)std::toupper(c); });
                return name;
            }
        }
        return "";
    }

    Color teamColor(const VersusMatch& match, int team)
    {
        for (int player = 0; player < match.getPlayerCount(); ++player)
        {
            if (match.getTeam(player) == team)
            {
                return playerColor(player);
            }
        }
        return kHudText;
    }

    // Small shells for the lives left
    void drawLives(int x, int y, int lives, bool fromRight, Color color)
    {
        for (int life = 0; life < lives; ++life)
        {
            int cx = fromRight ? x - 4 - life * 9 : x + 4 + life * 9;
            DrawEllipse(cx + 1, y + 1, 3.5f, 2.5f, kHudShadow);
            DrawEllipse(cx, y, 3.5f, 2.5f, color);
        }
    }
}

void drawVersusWorld(const VersusMatch& match, int tick, const std::vector<std::string>& names)
{
    const Arena& arena = match.getArena();
    float stageWidth = arena.getSettings().stageWidth;
    float sum = 0.0f;
    int counted = 0;
    for (int player = 0; player < match.getPlayerCount(); ++player)
    {
        if (!match.isOut(player))
        {
            sum += arena.getFighter(player).getX();
            ++counted;
        }
    }
    float focus = counted > 0 ? sum / (float)counted : stageWidth / 2;
    StageView view = StageView::follow(focus, stageWidth, PixelCanvas::WIDTH);
    LakeBackdrop::draw(view.cameraX, (float)GetTime());

    int freeze = arena.getSuperFreeze();
    if (freeze > 0)
    {
        DrawRectangle(0, 0, PixelCanvas::WIDTH, PixelCanvas::HEIGHT, Fade(Color{ 10, 6, 30, 255 }, 0.55f));
    }
    int hitstop = arena.getHitstop();
    for (int player = match.getPlayerCount() - 1; player >= 0; --player)
    {
        if (match.isOut(player) && match.getPhase() == Phase::Fighting)
        {
            continue; // Out of lives: gone from the beach
        }
        const Fighter& fighter = arena.getFighter(player);
        FighterState state = fighter.getState();
        bool reacting = state == FighterState::Hitstun || state == FighterState::Blockstun || state == FighterState::AirHit;
        float shake = (hitstop > 0 && reacting) ? ((hitstop % 2 == 0) ? 1.0f : -1.0f) : 0.0f;
        drawFighter(fighter, view, playerLook(player), shake);
    }
    for (const Arena::Projectile& projectile : arena.getProjectiles())
    {
        drawProjectile(projectile, view, tick);
    }
    if (freeze > 0)
    {
        drawLureFlash(arena.getFighter(arena.getFreezeOwner()), view, tick);
    }
    for (int player = 0; player < match.getPlayerCount(); ++player)
    {
        std::string name = nameOf(names, player);
        drawPlayerTag(arena.getFighter(player), view, player, name.c_str());
    }
}

void drawVersusHud(const VersusMatch& match, int tick, const std::vector<std::string>& names)
{
    const Arena& arena = match.getArena();
    bool lives = match.getRules().mode == MatchRules::Mode::Lives;
    const float barWidth = 150.0f;
    const float meterWidth = 72.0f;
    float rightX = PixelCanvas::WIDTH - 8.0f - barWidth;
    std::array<int, 2> rows{};
    for (int player = 0; player < match.getPlayerCount(); ++player)
    {
        const Fighter& fighter = arena.getFighter(player);
        int team = match.getTeam(player);
        bool left = team == 0;
        int row = rows[team]++;
        float y = 6.0f + 26.0f * (float)row;
        std::string name = nameOf(names, player);
        float health = match.isOut(player) ? 0.0f : (float)fighter.getHealth() / fighter.getMaxHealth();
        drawHealthBar(left ? 8.0f : rightX, y, barWidth, health, left, name.c_str());
        float meterX = left ? 8.0f : PixelCanvas::WIDTH - 8.0f - meterWidth;
        drawMeterBar(meterX, PixelCanvas::HEIGHT - 8.0f - 10.0f * (float)row, meterWidth, fighter.getMeter(), !left, tick);
        if (lives)
        {
            int x = left ? 8 + (int)barWidth : (int)rightX;
            drawLives(x, (int)y + 13, match.getLives(player), left, playerColor(player));
        }
    }
    if (!lives)
    {
        for (int team = 0; team < 2; ++team)
        {
            for (int round = 0; round < match.getRules().roundsToWin; ++round)
            {
                int pip = team == 0 ? 8 + (int)barWidth - 6 - round * 9 : (int)rightX + round * 9;
                DrawRectangle(pip - 1, 16, 8, 6, kHudShadow);
                DrawRectangle(pip, 17, 6, 4, round < match.getWins(team) ? teamColor(match, team) : Color{ 70, 60, 90, 255 });
            }
        }
    }
    int seconds = match.getSecondsLeft();
    std::string clock = seconds < 0 ? "--" : std::to_string(seconds);
    drawShadowTextCentred(clock, 4, seconds >= 0 && seconds <= 10 ? kHudWarning : kHudText, 20);
}

void drawVersusText(const VersusMatch& match, const std::vector<std::string>& names)
{
    int frame = match.getPhaseFrames();
    Phase phase = match.getPhase();
    bool lives = match.getRules().mode == MatchRules::Mode::Lives;
    if (phase == Phase::RoundIntro)
    {
        int need = match.getRules().roundsToWin - 1;
        bool final = !lives && match.getWins(0) == need && match.getWins(1) == need && need > 0;
        if (frame < VersusMatch::ROUND_INTRO_FRAMES - 30)
        {
            std::string title = lives ? "READY" : (final ? "FINAL ROUND" : TextFormat("ROUND %d", match.getRound()));
            drawShadowTextCentred(title, 76, kHudHighlight, 20);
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
    if (phase == Phase::Fighting)
    {
        // A count over each knocked out player's comeback
        for (int player = 0; player < match.getPlayerCount(); ++player)
        {
            if (match.getRespawnFrames(player) > 0)
            {
                std::string line = TextFormat("%s back in %d", nameOf(names, player).c_str(), (match.getRespawnFrames(player) + 59) / 60);
                drawShadowTextCentred(line, 44 + 12 * player, playerColor(player));
            }
        }
        return;
    }
    int winner = phase == Phase::MatchOver ? match.getMatchWinner() : match.getRoundWinner();
    if (phase == Phase::RoundOver)
    {
        drawShadowTextCentred(match.wasTimeUp() ? "TIME" : "K.O.", 64, kHudWarning, 20);
    }
    if (winner == VersusMatch::DRAW)
    {
        drawShadowTextCentred("DRAW", 90, kHudText, 20);
        return;
    }
    bool whole = phase == Phase::MatchOver || lives;
    std::string line = winnerLine(match, winner, names) + (whole ? " WINS THE MATCH" : " WINS");
    drawShadowTextCentred(line, phase == Phase::MatchOver ? 76 : 90, teamColor(match, winner), 20);
}
