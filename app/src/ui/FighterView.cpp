#include "FighterView.h"

#include "LakeBackdrop.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

#include <rlgl.h>

#include "../fighters/FighterPose.h"

static_assert(StageView::FLOOR_Y == (float)LakeBackdrop::FEET_Y, "Fighters must stand on the beach row that keeps pace with the camera");

namespace
{
    Color darken(Color color, float amount)
    {
        return Color{ (unsigned char)(color.r * (1.0f - amount)), (unsigned char)(color.g * (1.0f - amount)),
                      (unsigned char)(color.b * (1.0f - amount)), color.a };
    }

    Color mix(Color a, Color b, float t)
    {
        return Color{ (unsigned char)(a.r + (b.r - a.r) * t), (unsigned char)(a.g + (b.g - a.g) * t),
                      (unsigned char)(a.b + (b.b - a.b) * t), (unsigned char)(a.a + (b.a - a.a) * t) };
    }

    const Color kFoot{ 236, 150, 130, 255 };

    // The body upright, as the stance has it; toppling over is the pose's job
    Box bodyBox(const Fighter& fighter)
    {
        const CharacterData& data = fighter.getData();
        if (fighter.getState() == FighterState::Knockdown || fighter.getState() == FighterState::AirHit || fighter.getState() == FighterState::Dazed ||
            fighter.getState() == FighterState::KO || fighter.getState() == FighterState::GetUp)
        {
            return data.hurtStanding;
        }
        switch (fighter.getStance())
        {
        case Stance::Crouching:
            return data.hurtCrouching;
        case Stance::Airborne:
            return data.hurtAirborne;
        default:
            return data.hurtStanding;
        }
    }

    // How far the attacking limb is stretched out: growing in startup, full while active, pulling back in recovery
    float limbReach(const MoveData& move, int frame)
    {
        if (frame <= move.startup)
        {
            return (float)frame / (float)(move.startup + 1);
        }
        if (frame <= move.lastActive())
        {
            return 1.0f;
        }
        return 1.0f - (float)(frame - move.lastActive()) / (float)(move.recovery + 1);
    }

    std::uint32_t hashInts(int a, int b)
    {
        std::uint32_t h = (std::uint32_t)a * 374761393u + (std::uint32_t)b * 668265263u;
        h = (h ^ (h >> 13)) * 1274126177u;
        return h ^ (h >> 16);
    }

    void drawLimb(const Fighter& fighter, const StageView& view, const FighterLook& look, float shake)
    {
        const MoveData* pMove = fighter.getCurrentMove();
        if (pMove == nullptr || pMove->hitboxes.empty())
        {
            return;
        }
        // The hit that is out now, or the first one before any are
        const Box* pTarget = &pMove->hitboxes.front().box;
        for (const TimedBox& timed : pMove->hitboxes)
        {
            if (timed.covers(fighter.getMoveFrame()))
            {
                pTarget = &timed.box;
                break;
            }
        }
        const Box& target = *pTarget;
        float reach = limbReach(*pMove, fighter.getMoveFrame());
        // An arm's thickness through the middle of the hitbox, so big hitboxes don't hide the opponent
        float end = 4.0f + (target.x + target.w - 4.0f) * reach;
        float thickness = std::min(target.h, 12.0f);
        Box limb{ 0.0f, target.y + (target.h - thickness) / 2, end, thickness };
        Rect world = toWorld(limb, fighter.getX() + shake, fighter.getY(), fighter.getFacing());
        Color color = pMove->foot ? kFoot : darken(look.shell, 0.25f);
        DrawRectangleRounded(view.toScreen(world), 0.7f, 4, color);
    }

    void drawPattern(Vector2 center, float rx, float ry, int facing, const FighterLook& look)
    {
        if (look.striped)
        {
            for (int band = 1; band <= 3; ++band)
            {
                float baseY = center.y - ry + band * (2.0f * ry / 4.0f);
                Vector2 previous{};
                for (int step = 0; step <= 6; ++step)
                {
                    float x = center.x - rx * 0.8f + step * (rx * 1.6f / 6.0f);
                    float t = (x - center.x) / rx;
                    float halfHeight = ry * std::sqrt(std::max(0.0f, 1.0f - t * t)) * 0.85f;
                    float y = baseY + ((step % 2 == 0) ? -2.0f : 2.0f);
                    y = std::clamp(y, center.y - halfHeight, center.y + halfHeight);
                    Vector2 point{ std::round(x), std::round(y) };
                    if (step > 0)
                    {
                        DrawLineEx(previous, point, 2.0f, look.pattern);
                    }
                    previous = point;
                }
            }
            return;
        }

        // Rays fanning out from the hinge, like a lampmussel's shell
        Vector2 hinge{ std::round(center.x - facing * rx * 0.45f), std::round(center.y - ry * 0.6f) };
        for (int ray = 0; ray < 5; ++ray)
        {
            float angle = (-20.0f + ray * 40.0f) * DEG2RAD;
            Vector2 end{ std::round(center.x + facing * rx * 0.85f * std::cos(angle)), std::round(center.y + ry * 0.85f * std::sin(angle)) };
            DrawLineV(hinge, end, look.pattern);
        }
    }
}

StageView StageView::follow(float focusX, float stageWidth, int canvasWidth)
{
    StageView view;
    float width = (float)canvasWidth;
    float left = width >= stageWidth ? (stageWidth - width) / 2 : std::clamp(focusX - width / 2, 0.0f, stageWidth - width);
    view.cameraX = std::round(left);
    return view;
}

Vector2 StageView::toScreen(float x, float y) const
{
    return Vector2{ std::round(x - cameraX), std::round(floorY - y) };
}

Rectangle StageView::toScreen(const Rect& rect) const
{
    Vector2 topLeft = toScreen(rect.left, rect.top);
    Vector2 bottomRight = toScreen(rect.right, rect.bottom);
    return Rectangle{ topLeft.x, topLeft.y, bottomRight.x - topLeft.x, bottomRight.y - topLeft.y };
}

const FighterLook& playerLook(int player)
{
    static const FighterLook kLooks[4] = {
        { Color{ 178, 150, 72, 255 }, Color{ 70, 105, 45, 255 }, false },
        { Color{ 112, 140, 76, 255 }, Color{ 40, 66, 34, 255 }, false },
        { Color{ 118, 134, 168, 255 }, Color{ 46, 58, 92, 255 }, false },
        { Color{ 186, 118, 104, 255 }, Color{ 96, 48, 44, 255 }, false },
    };
    return kLooks[(player % 4 + 4) % 4];
}

Color playerColor(int player)
{
    static const Color kColors[4] = { Color{ 255, 200, 90, 255 }, Color{ 150, 230, 120, 255 }, Color{ 140, 190, 255, 255 }, Color{ 255, 150, 140, 255 } };
    return kColors[(player % 4 + 4) % 4];
}

void drawPlayerTag(const Fighter& fighter, const StageView& view, int player, const char* pLabel)
{
    if (fighter.isDefeated())
    {
        return;
    }
    const char* label = pLabel != nullptr ? pLabel : TextFormat("P%d", player + 1);
    Vector2 top = view.toScreen(fighter.getX(), fighter.getY() + fighter.getData().hurtStanding.h + 6.0f);
    int x = (int)top.x - MeasureText(label, 10) / 2;
    int y = (int)top.y - 10;
    DrawText(label, x + 1, y + 1, 10, Color{ 20, 14, 34, 255 });
    DrawText(label, x, y, 10, playerColor(player));
    DrawTriangle(Vector2{ top.x - 3.0f, top.y + 1.0f }, Vector2{ top.x, top.y + 4.0f }, Vector2{ top.x + 3.0f, top.y + 1.0f }, playerColor(player));
}

void drawFighter(const Fighter& fighter, const StageView& view, const FighterLook& look, float shake)
{
    int facing = fighter.getFacing();
    FighterState state = fighter.getState();

    Vector2 shadow = view.toScreen(fighter.getX(), 0.0f);
    float shadowSize = std::max(0.5f, 1.0f - fighter.getY() / 120.0f);
    float shadowWidth = std::max(10.0f, fighter.getData().pushboxWidth * 0.7f);
    DrawEllipse((int)shadow.x, (int)shadow.y, shadowWidth * shadowSize, 3.0f * shadowSize, Fade(BLACK, 0.3f));

    FighterPose pose = poseFor(fighter);
    float nudge = shake + pose.offsetX * (float)facing;
    drawLimb(fighter, view, look, nudge);

    Rect world = toWorld(bodyBox(fighter), fighter.getX() + nudge, fighter.getY() + pose.offsetY, facing);
    float width = world.right - world.left;
    float height = world.top - world.bottom;
    float rx = width / 2;
    float ry = height / 2;
    Vector2 feet = view.toScreen((world.left + world.right) / 2, world.bottom);

    // Leaning and squashing about the feet, toppling backward onto the sand, and rolling about the middle
    float lying = pose.lying;
    float angle = (pose.tilt * (1.0f - lying) - 90.0f * lying) * (float)facing;
    rlPushMatrix();
    rlTranslatef(feet.x + (float)facing * lying * ry, feet.y - lying * rx, 0.0f);
    rlRotatef(angle, 0.0f, 0.0f, 1.0f);
    rlScalef(pose.scaleX, pose.scaleY, 1.0f);
    rlTranslatef(0.0f, -ry, 0.0f);
    rlRotatef(pose.spin * (float)facing, 0.0f, 0.0f, 1.0f);
    Vector2 center{ 0.0f, 0.0f };

    if (pose.footOut)
    {
        // The mussel's foot, shuffling out under the shell
        DrawEllipse((int)std::round(pose.foot * rx * 0.35f * (float)facing), (int)std::round(ry - 1.0f), std::max(3.0f, rx * 0.35f), 3.0f, kFoot);
    }

    Color shell = look.shell;
    if (state == FighterState::Hitstun || state == FighterState::AirHit)
    {
        shell = mix(shell, Color{ 255, 90, 80, 255 }, 0.45f);
    }
    if (fighter.getArmorFlash() > 0)
    {
        shell = mix(shell, Color{ 255, 255, 255, 255 }, 0.6f); // Armor soaking a hit
    }
    DrawEllipse((int)center.x, (int)center.y, rx, ry, shell);
    drawPattern(center, rx, ry, facing, look);
    DrawEllipseLines((int)center.x, (int)center.y, rx, ry, darken(shell, 0.55f));

    Vector2 eye{ std::round(center.x + facing * rx * 0.5f), std::round(center.y - ry * 0.25f) };
    if (pose.eyesShut)
    {
        DrawLineV({ eye.x - 2.0f, eye.y }, { eye.x + 3.0f, eye.y }, BLACK);
    }
    else
    {
        DrawCircleV(eye, 3.0f, RAYWHITE);
        DrawRectangle((int)eye.x + (facing > 0 ? 0 : -1), (int)eye.y - 1, 2, 2, BLACK);
    }
    rlPopMatrix();

    if (fighter.isGuarding())
    {
        float start = facing > 0 ? -60.0f : 120.0f;
        float radius = std::max(rx, ry) + 3.0f;
        DrawRing(Vector2{ feet.x, feet.y - ry }, radius, radius + 2.0f, start, start + 120.0f, 16, Fade(Color{ 140, 210, 255, 255 }, 0.8f));
    }
}

void drawFighterBoxes(const Fighter& fighter, const StageView& view)
{
    DrawRectangleLinesEx(view.toScreen(fighter.getPushbox()), 1.0f, Fade(LIGHTGRAY, 0.7f));

    for (const Rect& hurt : fighter.getHurtboxes())
    {
        Rectangle rect = view.toScreen(hurt);
        DrawRectangleRec(rect, Fade(Color{ 60, 140, 255, 255 }, 0.2f));
        DrawRectangleLinesEx(rect, 1.0f, Color{ 90, 170, 255, 255 });
    }
    for (const Rect& hit : fighter.getHitboxes())
    {
        Rectangle rect = view.toScreen(hit);
        DrawRectangleRec(rect, Fade(RED, 0.35f));
        DrawRectangleLinesEx(rect, 1.0f, RED);
    }

    Vector2 feet = view.toScreen(fighter.getX(), fighter.getY());
    DrawLineV({ feet.x - 3.0f, feet.y }, { feet.x + 4.0f, feet.y }, YELLOW);
    DrawLineV({ feet.x, feet.y - 3.0f }, { feet.x, feet.y + 4.0f }, YELLOW);
}

void drawProjectile(const Arena::Projectile& projectile, const StageView& view, int tick)
{
    Vector2 center = view.toScreen(projectile.x, projectile.y);
    if (projectile.team != 0)
    {
        // An enemy's spit: a striped juvenile shell tumbling through the air
        float spin = (float)tick * 0.3f * (float)projectile.facing;
        DrawEllipse((int)center.x, (int)center.y, 6.0f, 5.0f, Color{ 214, 196, 150, 255 });
        for (int band = -1; band <= 1; ++band)
        {
            float offset = std::sin(spin + (float)band) * 2.0f;
            DrawLineV({ center.x - 4.0f, center.y + (float)band * 2.0f + offset * 0.3f }, { center.x + 4.0f, center.y + (float)band * 2.0f - offset * 0.3f },
                      Color{ 80, 60, 40, 255 });
        }
        DrawEllipseLines((int)center.x, (int)center.y, 6.0f, 5.0f, Color{ 60, 44, 30, 255 });
        return;
    }
    DrawEllipse((int)center.x, (int)center.y, 9.0f, 7.0f, Fade(Color{ 70, 150, 200, 255 }, 0.55f));
    DrawEllipseLines((int)center.x, (int)center.y, 9.0f, 7.0f, Fade(Color{ 230, 250, 255, 255 }, 0.9f));
    for (int larva = 0; larva < 9; ++larva)
    {
        float angle = (float)(hashInts(larva, 7) % 628) / 100.0f + (float)tick * 0.08f * (larva % 2 == 0 ? 1.0f : -1.0f);
        float radius = 2.0f + (float)(hashInts(larva, 3) % 5);
        int x = (int)std::lround(center.x + std::cos(angle) * radius * 1.3f);
        int y = (int)std::lround(center.y + std::sin(angle) * radius * 0.9f);
        DrawRectangle(x, y, 2, 2, Color{ 244, 236, 210, 255 });
        DrawPixel(x + (projectile.facing > 0 ? 0 : 1), y + 1, Color{ 150, 118, 86, 255 });
    }
}

void drawLureFlash(const Fighter& fighter, const StageView& view, int frame)
{
    int facing = fighter.getFacing();
    Vector2 lure = view.toScreen(fighter.getX() + (float)facing * 22.0f, fighter.getY() + 34.0f);
    float ring = 6.0f + (float)(frame % 16);
    DrawCircleLinesV(lure, ring, Fade(Color{ 255, 240, 200, 255 }, 1.0f - (float)(frame % 16) / 16.0f));

    // A little fish-shaped flap of mantle, flickering as it waves
    Color body = (frame / 3) % 2 == 0 ? Color{ 255, 170, 80, 255 } : Color{ 255, 236, 200, 255 };
    DrawEllipse((int)lure.x, (int)lure.y, 6.0f, 3.0f, body);
    float tailX = lure.x - (float)facing * 6.0f;
    float wave = (frame / 4) % 2 == 0 ? 2.0f : -2.0f;
    DrawTriangle({ tailX, lure.y }, { tailX - (float)facing * 4.0f, lure.y - 3.0f + wave }, { tailX - (float)facing * 4.0f, lure.y + 3.0f + wave }, body);
    DrawTriangle({ tailX, lure.y }, { tailX - (float)facing * 4.0f, lure.y + 3.0f + wave }, { tailX - (float)facing * 4.0f, lure.y - 3.0f + wave }, body);
    DrawPixel((int)(lure.x + (float)facing * 3.0f), (int)lure.y - 1, BLACK);
}
