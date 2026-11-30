#include "InputDisplay.h"

#include <algorithm>
#include <cmath>

#include "../input/Direction.h"

namespace
{
    const Color kPanel = { 8, 24, 40, 190 };
    const Color kShell = { 110, 200, 255, 255 };
    const Color kFoot = { 255, 170, 90, 255 };
    const Color kDim = { 70, 90, 110, 255 };

    void drawAttackButton(Vector2 center, float radius, const char* label, bool held, Color color)
    {
        if (held)
        {
            DrawCircleV(center, radius, color);
        }
        else
        {
            DrawCircleV(center, radius, Fade(color, 0.12f));
            DrawCircleLinesV(center, radius, Fade(color, 0.6f));
        }
        int fontSize = 18;
        DrawText(label, (int)(center.x - MeasureText(label, fontSize) / 2.0f), (int)(center.y - fontSize / 2.0f), fontSize,
                 held ? BLACK : Fade(RAYWHITE, 0.7f));
    }

    void drawPill(Rectangle bounds, const char* label, bool held)
    {
        Color color = { 200, 230, 160, 255 };
        if (held)
        {
            DrawRectangleRounded(bounds, 0.5f, 8, color);
        }
        else
        {
            DrawRectangleRoundedLinesEx(bounds, 0.5f, 8, 1.0f, Fade(color, 0.6f));
        }
        int fontSize = 14;
        DrawText(label, (int)(bounds.x + (bounds.width - MeasureText(label, fontSize)) / 2), (int)(bounds.y + (bounds.height - fontSize) / 2),
                 fontSize, held ? BLACK : Fade(RAYWHITE, 0.7f));
    }

    Color labelColor(Button button)
    {
        return static_cast<int>(button) < static_cast<int>(Button::LF) ? kShell : kFoot;
    }
}

void drawDirectionArrow(Vector2 center, float size, int direction, Color color)
{
    if (direction == 5)
    {
        DrawCircleV(center, size * 0.14f, color);
        return;
    }

    float x = (float)directionX(direction);
    float y = (float)-directionY(direction);
    float length = std::sqrt(x * x + y * y);
    x /= length;
    y /= length;

    Vector2 tail = { center.x - x * size * 0.4f, center.y - y * size * 0.4f };
    Vector2 neck = { center.x + x * size * 0.1f, center.y + y * size * 0.1f };
    Vector2 head = { center.x + x * size * 0.22f, center.y + y * size * 0.22f };
    DrawLineEx(tail, neck, size * 0.14f, color);
    DrawPoly(head, 3, size * 0.26f, std::atan2(y, x) * RAD2DEG, color);
}

void InputDisplay::drawLive(const InputFrame& frame, Vector2 topLeft) const
{
    const float width = 400.0f;
    const float height = 130.0f;
    DrawRectangleRounded({ topLeft.x, topLeft.y, width, height }, 0.15f, 8, kPanel);

    Vector2 gate = { topLeft.x + 65.0f, topLeft.y + 65.0f };
    const float gateRadius = 42.0f;
    DrawCircleV(gate, gateRadius, Fade(BLACK, 0.35f));
    DrawCircleLinesV(gate, gateRadius, kDim);
    for (int direction = 1; direction <= 9; ++direction)
    {
        if (direction == 5)
        {
            continue;
        }
        Vector2 dot = { gate.x + directionX(direction) * gateRadius * 0.75f, gate.y - directionY(direction) * gateRadius * 0.75f };
        DrawCircleV(dot, 3.0f, kDim);
    }

    float x = (float)directionX(frame.direction);
    float y = (float)-directionY(frame.direction);
    if (x != 0.0f && y != 0.0f)
    {
        x *= 0.7071f;
        y *= 0.7071f;
    }
    Vector2 ball = { gate.x + x * gateRadius * 0.75f, gate.y + y * gateRadius * 0.75f };
    DrawLineEx(gate, ball, 6.0f, Fade(RAYWHITE, 0.5f));
    DrawCircleV(ball, 14.0f, RAYWHITE);
    DrawText(TextFormat("%d", frame.direction), (int)(gate.x - 4), (int)(gate.y + gateRadius + 4), 10, kDim);

    const char* labels[3] = { "L", "M", "H" };
    float buttonsLeft = topLeft.x + 190.0f;
    for (int i = 0; i < 3; ++i)
    {
        Vector2 shellCenter = { buttonsLeft + i * 48.0f, topLeft.y + 38.0f };
        Vector2 footCenter = { buttonsLeft + i * 48.0f, topLeft.y + 88.0f };
        drawAttackButton(shellCenter, 19.0f, labels[i], frame.isHeld(static_cast<Button>((int)Button::LS + i)), kShell);
        drawAttackButton(footCenter, 19.0f, labels[i], frame.isHeld(static_cast<Button>((int)Button::LF + i)), kFoot);
    }
    DrawText("Shell", (int)(buttonsLeft - 70), (int)(topLeft.y + 31), 14, kShell);
    DrawText("Foot", (int)(buttonsLeft - 70), (int)(topLeft.y + 81), 14, kFoot);

    drawPill({ topLeft.x + width - 78.0f, topLeft.y + 26.0f, 64.0f, 24.0f }, "Throw", frame.isHeld(Button::Throw));
    drawPill({ topLeft.x + width - 78.0f, topLeft.y + 76.0f, 64.0f, 24.0f }, "Start", frame.isHeld(Button::Start));
}

void InputDisplay::drawHistory(Vector2 topLeft, int maxRows) const
{
    const float rowHeight = 26.0f;
    const float width = 190.0f;
    const auto& entries = mHistory.getEntries();
    int rows = std::min(maxRows, (int)entries.size());
    DrawRectangleRounded({ topLeft.x, topLeft.y, width, rowHeight * maxRows + 12.0f }, 0.05f, 8, kPanel);

    for (int row = 0; row < rows; ++row)
    {
        const InputHistory::Entry& entry = entries[row];
        float y = topLeft.y + 6.0f + row * rowHeight;
        Color fade = Fade(RAYWHITE, 1.0f - row * 0.035f);

        DrawText(TextFormat("%2d", entry.frames), (int)(topLeft.x + 10), (int)(y + 5), 16, Fade(kDim, fade.a / 255.0f));
        drawDirectionArrow({ topLeft.x + 52.0f, y + rowHeight / 2 }, 20.0f, entry.direction, fade);

        float labelX = topLeft.x + 72.0f;
        for (int button = 0; button < BUTTON_COUNT; ++button)
        {
            Button b = static_cast<Button>(button);
            if ((entry.pressed & maskOf(b)) == 0 || b == Button::Start)
            {
                continue;
            }
            const char* label = b == Button::Throw ? "T" : buttonLabel(b);
            DrawText(label, (int)labelX, (int)(y + 5), 16, Fade(labelColor(b), fade.a / 255.0f));
            labelX += (float)MeasureText(label, 16) + 6.0f;
        }
    }
}
