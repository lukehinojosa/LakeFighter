#include "FighterView.h"

#include <algorithm>
#include <cmath>

namespace
{
    const float kWorldHeight = 720.0f;
    const float kFloorMargin = 110.0f;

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

    Box bodyBox(const Fighter& fighter)
    {
        const CharacterData& data = fighter.getData();
        if (fighter.getState() == FighterState::Knockdown || fighter.getState() == FighterState::AirHit)
        {
            return Box{ -75.0f, 0.0f, 150.0f, 50.0f };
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

    void drawLimb(const Fighter& fighter, const StageView& view, const FighterLook& look, float shake)
    {
        const MoveData* pMove = fighter.getCurrentMove();
        if (pMove == nullptr || pMove->hitboxes.empty())
        {
            return;
        }
        const Box& target = pMove->hitboxes.front().box;
        float reach = limbReach(*pMove, fighter.getMoveFrame());
        float end = 10.0f + (target.x + target.w - 10.0f) * reach;
        Box limb{ 0.0f, target.y, end, target.h };
        Rect world = toWorld(limb, fighter.getX() + shake, fighter.getY(), fighter.getFacing());
        Color color = pMove->foot ? Color{ 236, 150, 130, 255 } : darken(look.shell, 0.25f);
        DrawRectangleRounded(view.toScreen(world), 0.7f, 8, color);
    }

    void drawPattern(Vector2 center, float rx, float ry, int facing, const FighterLook& look, float scale)
    {
        if (look.striped)
        {
            for (int band = 1; band <= 3; ++band)
            {
                float baseY = center.y - ry + band * (2.0f * ry / 4.0f);
                Vector2 previous{};
                for (int step = 0; step <= 8; ++step)
                {
                    float x = center.x - rx * 0.85f + step * (rx * 1.7f / 8.0f);
                    float t = (x - center.x) / rx;
                    float halfHeight = ry * std::sqrt(std::max(0.0f, 1.0f - t * t)) * 0.85f;
                    float y = baseY + ((step % 2 == 0) ? -ry * 0.12f : ry * 0.12f);
                    y = std::clamp(y, center.y - halfHeight, center.y + halfHeight);
                    Vector2 point{ x, y };
                    if (step > 0)
                    {
                        DrawLineEx(previous, point, 5.0f * scale, look.pattern);
                    }
                    previous = point;
                }
            }
            return;
        }

        // Rays fanning out from the hinge, like a lampmussel's shell
        Vector2 hinge{ center.x - facing * rx * 0.45f, center.y - ry * 0.6f };
        for (int ray = 0; ray < 5; ++ray)
        {
            float angle = (-20.0f + ray * 40.0f) * DEG2RAD;
            Vector2 end{ center.x + facing * rx * 0.9f * std::cos(angle), center.y + ry * 0.9f * std::sin(angle) };
            DrawLineEx(hinge, end, 3.0f * scale, Fade(look.pattern, 0.8f));
        }
    }
}

StageView StageView::follow(float focusX, float stageWidth, int screenWidth, int screenHeight)
{
    StageView view;
    view.scale = (float)screenHeight / kWorldHeight;
    view.screenWidth = (float)screenWidth;
    view.floorY = (float)screenHeight - kFloorMargin * view.scale;
    float viewWidth = (float)screenWidth / view.scale;
    if (viewWidth >= stageWidth)
    {
        view.cameraX = stageWidth / 2;
    }
    else
    {
        view.cameraX = std::clamp(focusX, viewWidth / 2, stageWidth - viewWidth / 2);
    }
    return view;
}

Vector2 StageView::toScreen(float x, float y) const
{
    return Vector2{ (x - cameraX) * scale + screenWidth / 2, floorY - y * scale };
}

Rectangle StageView::toScreen(const Rect& rect) const
{
    Vector2 topLeft = toScreen(rect.left, rect.top);
    return Rectangle{ topLeft.x, topLeft.y, (rect.right - rect.left) * scale, (rect.top - rect.bottom) * scale };
}

void drawFighter(const Fighter& fighter, const StageView& view, const FighterLook& look, float shake)
{
    int facing = fighter.getFacing();
    FighterState state = fighter.getState();

    Vector2 shadow = view.toScreen(fighter.getX(), 0.0f);
    float shadowSize = std::max(0.4f, 1.0f - fighter.getY() / 300.0f);
    DrawEllipse((int)shadow.x, (int)shadow.y, 50.0f * view.scale * shadowSize, 8.0f * view.scale * shadowSize, Fade(BLACK, 0.3f));

    drawLimb(fighter, view, look, shake);

    Rectangle body = view.toScreen(toWorld(bodyBox(fighter), fighter.getX() + shake, fighter.getY(), facing));
    Vector2 center{ body.x + body.width / 2, body.y + body.height / 2 };
    float rx = body.width / 2;
    float ry = body.height / 2;

    Color shell = look.shell;
    if (state == FighterState::Hitstun || state == FighterState::AirHit)
    {
        shell = mix(shell, Color{ 255, 90, 80, 255 }, 0.45f);
    }
    DrawEllipse((int)center.x, (int)center.y, rx, ry, shell);
    drawPattern(center, rx, ry, facing, look, view.scale);
    DrawEllipseLines((int)center.x, (int)center.y, rx, ry, darken(shell, 0.5f));

    Vector2 eye{ center.x + facing * rx * 0.5f, center.y - ry * 0.25f };
    if (state == FighterState::Knockdown || state == FighterState::AirHit)
    {
        DrawLineEx({ eye.x - 6.0f * view.scale, eye.y }, { eye.x + 6.0f * view.scale, eye.y }, 3.0f * view.scale, BLACK);
    }
    else
    {
        DrawCircleV(eye, 8.0f * view.scale, RAYWHITE);
        DrawCircleV({ eye.x + facing * 3.0f * view.scale, eye.y }, 4.0f * view.scale, BLACK);
    }

    if (fighter.isGuarding())
    {
        float start = facing > 0 ? -60.0f : 120.0f;
        float radius = std::max(rx, ry) + 6.0f * view.scale;
        DrawRing(center, radius, radius + 6.0f * view.scale, start, start + 120.0f, 24, Fade(Color{ 140, 210, 255, 255 }, 0.8f));
    }
}

void drawFighterBoxes(const Fighter& fighter, const StageView& view)
{
    Rectangle push = view.toScreen(fighter.getPushbox());
    DrawRectangleLinesEx(push, 1.0f, Fade(LIGHTGRAY, 0.7f));

    for (const Rect& hurt : fighter.getHurtboxes())
    {
        Rectangle rect = view.toScreen(hurt);
        DrawRectangleRec(rect, Fade(Color{ 60, 140, 255, 255 }, 0.2f));
        DrawRectangleLinesEx(rect, 2.0f, Color{ 90, 170, 255, 255 });
    }
    for (const Rect& hit : fighter.getHitboxes())
    {
        Rectangle rect = view.toScreen(hit);
        DrawRectangleRec(rect, Fade(RED, 0.35f));
        DrawRectangleLinesEx(rect, 2.0f, RED);
    }

    Vector2 feet = view.toScreen(fighter.getX(), fighter.getY());
    DrawLineEx({ feet.x - 8.0f, feet.y }, { feet.x + 8.0f, feet.y }, 2.0f, YELLOW);
    DrawLineEx({ feet.x, feet.y - 8.0f }, { feet.x, feet.y + 8.0f }, 2.0f, YELLOW);
}
