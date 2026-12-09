#include "EncounterView.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include <raylib.h>

#include "FighterView.h"
#include "Hud.h"
#include "PixelCanvas.h"

namespace
{
    const FighterLook kStrikerLook{ Color{ 214, 196, 150, 255 }, Color{ 80, 60, 40, 255 }, true };
    const FighterLook kVeligerLook{ Color{ 238, 228, 200, 255 }, Color{ 150, 124, 90, 255 }, true };
    const FighterLook kLasherLook{ Color{ 176, 156, 104, 255 }, Color{ 56, 44, 28, 255 }, true };
    const FighterLook kSpitterLook{ Color{ 196, 190, 172, 255 }, Color{ 70, 72, 84, 255 }, true };
    const FighterLook kColonyLook{ Color{ 142, 122, 92, 255 }, Color{ 44, 34, 24, 255 }, true };
    const FighterLook kRivalLook{ Color{ 64, 54, 46, 255 }, Color{ 236, 220, 176, 255 }, true };
    const int kPopupFrames = 50;

    const FighterLook& lookFor(const Encounter& encounter, int slot)
    {
        if (encounter.isPlayer(slot))
        {
            return playerLook(slot);
        }
        const std::string& name = encounter.getArena().getFighter(slot).getData().name;
        if (name == "Veliger")
        {
            return kVeligerLook;
        }
        if (name == "Byssal Lasher")
        {
            return kLasherLook;
        }
        if (name == "Spitter")
        {
            return kSpitterLook;
        }
        if (name == "Colony")
        {
            return kColonyLook;
        }
        if (name == "Dreissena")
        {
            return kRivalLook;
        }
        return kStrikerLook;
    }

    void drawDazedMarker(const Encounter& encounter, int slot, const StageView& view, int uiTick, bool collectable)
    {
        // The reattach timer runs down under the body, turning red as it nears the end
        const Fighter& enemy = encounter.getArena().getFighter(slot);
        float left = (float)encounter.getReattachLeft(slot) / (float)std::max(1, encounter.getSettings().reattachFrames);
        Vector2 base = view.toScreen(enemy.getX(), 0.0f);
        int width = 28;
        int x = (int)base.x - width / 2;
        int y = (int)base.y + 6;
        DrawRectangle(x - 1, y - 1, width + 2, 4, kHudShadow);
        Color color = left > 0.5f ? Color{ 120, 220, 120, 255 } : (left > 0.25f ? Color{ 250, 200, 70, 255 } : Color{ 240, 90, 70, 255 });
        bool blink = left < 0.25f && (uiTick / 8) % 2 == 0;
        DrawRectangle(x, y, (int)std::round(width * left), 2, blink ? RAYWHITE : color);

        float lyingHeight = std::max(8.0f, enemy.getData().hurtStanding.w * 0.6f);
        Vector2 top = view.toScreen(enemy.getX(), lyingHeight + 6.0f);
        if (collectable)
        {
            const char* prompt = "COLLECT";
            int bob = (uiTick / 10) % 2;
            drawShadowText(prompt, (int)top.x - MeasureText(prompt, 10) / 2, (int)top.y - 6 - bob, kHudHighlight);
            return;
        }
        // Little stars circling a dazed head
        for (int star = 0; star < 3; ++star)
        {
            float angle = (float)uiTick * 0.08f + (float)star * 2.094f;
            int sx = (int)std::round(top.x + std::cos(angle) * 9.0f);
            int sy = (int)std::round(top.y + std::sin(angle) * 3.0f);
            DrawRectangle(sx, sy, 2, 2, Color{ 255, 236, 140, 255 });
        }
    }

    void drawEnemyHealth(const Fighter& enemy, const StageView& view)
    {
        float ratio = (float)enemy.getHealth() / (float)enemy.getMaxHealth();
        Vector2 top = view.toScreen(enemy.getX(), enemy.getY() + enemy.getData().hurtStanding.h + 6.0f);
        int width = 24;
        int x = (int)top.x - width / 2;
        DrawRectangle(x - 1, (int)top.y - 1, width + 2, 4, kHudShadow);
        DrawRectangle(x, (int)top.y, width, 2, Color{ 120, 30, 30, 255 });
        DrawRectangle(x, (int)top.y, (int)std::round(width * ratio), 2, Color{ 250, 210, 70, 255 });
    }
}

void drawEncounter(const Encounter& encounter, float cameraX, int tick, int uiTick, bool showBoxes, bool allowCollect, bool showEnemyHealth, int hiddenSlot)
{
    StageView view;
    view.cameraX = std::round(cameraX);
    const Arena& arena = encounter.getArena();
    int freeze = arena.getSuperFreeze();
    if (freeze > 0)
    {
        DrawRectangle(0, 0, PixelCanvas::WIDTH, PixelCanvas::HEIGHT, Fade(Color{ 10, 6, 30, 255 }, 0.55f));
    }

    int hitstop = arena.getHitstop();
    auto draw = [&](int slot) {
        const Fighter& fighter = arena.getFighter(slot);
        FighterState state = fighter.getState();
        bool reacting = state == FighterState::Hitstun || state == FighterState::Blockstun || state == FighterState::AirHit;
        float shake = (hitstop > 0 && reacting) ? ((hitstop % 2 == 0) ? 1.0f : -1.0f) : 0.0f;
        drawFighter(fighter, view, lookFor(encounter, slot), shake);
        if (showBoxes)
        {
            drawFighterBoxes(fighter, view);
        }
    };
    for (int pass = 0; pass < 2; ++pass)
    {
        for (int slot = 0; slot < arena.getSlotCount(); ++slot)
        {
            if (!encounter.isPlayer(slot) && arena.isActive(slot) && (arena.getFighter(slot).getState() == FighterState::Dazed) == (pass == 0))
            {
                draw(slot);
            }
        }
    }
    for (int player = encounter.getPlayerCount() - 1; player >= 0; --player)
    {
        if (player != hiddenSlot)
        {
            draw(player);
        }
    }

    for (const Arena::Projectile& projectile : arena.getProjectiles())
    {
        drawProjectile(projectile, view, tick);
    }
    if (freeze > 0)
    {
        drawLureFlash(arena.getFighter(arena.getFreezeOwner()), view, tick);
    }

    std::vector<int> collectable;
    for (int player = 0; player < encounter.getPlayerCount() && allowCollect; ++player)
    {
        collectable.push_back(encounter.findCollectable(player));
    }
    for (int slot = 0; slot < arena.getSlotCount(); ++slot)
    {
        if (encounter.isPlayer(slot) || !arena.isActive(slot))
        {
            continue;
        }
        const Fighter& enemy = arena.getFighter(slot);
        if (enemy.getState() == FighterState::Dazed)
        {
            bool reachable = std::find(collectable.begin(), collectable.end(), slot) != collectable.end();
            drawDazedMarker(encounter, slot, view, uiTick, reachable);
        }
        else if (!enemy.isDefeated() && showEnemyHealth)
        {
            drawEnemyHealth(enemy, view);
        }
    }
    if (encounter.getPlayerCount() > 1)
    {
        for (int player = 0; player < encounter.getPlayerCount(); ++player)
        {
            if (player != hiddenSlot)
            {
                drawPlayerTag(arena.getFighter(player), view, player);
            }
        }
    }
}

void drawPlayerBars(const Encounter& encounter, float width, int tick)
{
    bool two = encounter.getPlayerCount() > 1;
    for (int player = 0; player < encounter.getPlayerCount(); ++player)
    {
        const Fighter& fighter = encounter.getArena().getFighter(player);
        std::string name = two ? std::string(player == 0 ? "P1 " : "P2 ") + fighter.getData().name : fighter.getData().name;
        float y = 6.0f + 22.0f * (float)player;
        drawHealthBar(8.0f, y, width, (float)fighter.getHealth() / fighter.getMaxHealth(), true, name.c_str());
        drawMeterBar(8.0f, PixelCanvas::HEIGHT - 8.0f - 10.0f * (float)player, 72.0f, fighter.getMeter(), false, tick);
    }
}

void drawEncounterHud(const Encounter& encounter, int score, int tick)
{
    drawPlayerBars(encounter, encounter.getPlayerCount() > 1 ? 140.0f : 168.0f, tick);

    // Collected count as a row of pips under a label, with the score beneath
    int quota = encounter.getSettings().quota;
    int right = PixelCanvas::WIDTH - 8;
    std::string label = TextFormat("COLLECTED %d/%d", encounter.getCollected(), quota);
    drawShadowText(label, right - MeasureText(label.c_str(), 10), 5, kHudText);
    for (int pip = 0; pip < quota; ++pip)
    {
        int x = right - (quota - pip) * 9 + 2;
        bool done = pip < encounter.getCollected();
        DrawRectangle(x - 1, 17, 8, 6, kHudShadow);
        DrawRectangle(x, 18, 6, 4, done ? kHudHighlight : Color{ 70, 60, 90, 255 });
    }
    std::string line = TextFormat("SCORE %06d", score);
    drawShadowText(line, right - MeasureText(line.c_str(), 10), 27, kHudText);
}

void CollectPopup::reset(const Encounter& encounter)
{
    mSeen = encounter.getCollectEvents();
    mFrames = 0;
}

void CollectPopup::tick(const Encounter& encounter)
{
    if (mFrames > 0)
    {
        --mFrames;
    }
    if (encounter.getCollectEvents() != mSeen)
    {
        mSeen = encounter.getCollectEvents();
        mScore = encounter.getLastCollectScore();
        mX = encounter.getLastCollectX();
        mFrames = kPopupFrames;
    }
}

void CollectPopup::draw(float cameraX) const
{
    if (mFrames <= 0)
    {
        return;
    }
    StageView view;
    view.cameraX = std::round(cameraX);
    Vector2 at = view.toScreen(mX, 40.0f + (kPopupFrames - mFrames) * 0.4f);
    std::string line = TextFormat("+%d", mScore);
    float alpha = std::min(1.0f, mFrames / 15.0f);
    drawShadowText(line, (int)at.x - MeasureText(line.c_str(), 10) / 2, (int)at.y, Fade(kHudHighlight, alpha));
}
