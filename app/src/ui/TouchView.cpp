#include "TouchView.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include <raylib.h>

namespace
{
    const Color kRim{ 230, 240, 255, 255 };
    const Color kFill{ 20, 30, 50, 255 };
    const Color kShell{ 214, 186, 110, 255 };
    const Color kFoot{ 236, 150, 130, 255 };

    Color padColor(Button button)
    {
        switch (button)
        {
        case Button::LS:
        case Button::MS:
        case Button::HS:
            return kShell;
        case Button::LF:
        case Button::MF:
        case Button::HF:
            return kFoot;
        default:
            return kRim;
        }
    }

    void drawCentredText(const char* text, float x, float y, int size, Color color)
    {
        int width = MeasureText(text, size);
        DrawText(text, (int)std::lround(x - width / 2.0f), (int)std::lround(y - size / 2.0f), size, color);
    }

    void drawPad(const TouchControls::Pad& pad, TouchControls::Layout layout)
    {
        Vector2 centre{ pad.x, pad.y };
        Color tint = layout == TouchControls::Layout::Menu ? kRim : padColor(pad.button);
        DrawCircleV(centre, pad.radius, Fade(pad.held ? tint : kFill, pad.held ? 0.55f : 0.3f));
        DrawRing(centre, pad.radius - 2.0f, pad.radius, 0.0f, 360.0f, 32, Fade(tint, pad.held ? 0.95f : 0.6f));
        if (pad.button == Button::Start)
        {
            // A pause sign rather than words, as it's small
            float barWidth = pad.radius * 0.22f;
            float barHeight = pad.radius * 0.8f;
            for (int side = -1; side <= 1; side += 2)
            {
                DrawRectangleRec(Rectangle{ pad.x + side * barWidth * 1.1f - barWidth / 2, pad.y - barHeight / 2, barWidth, barHeight }, Fade(kRim, 0.8f));
            }
            return;
        }
        int size = std::max(10, (int)(pad.radius * (pad.label[2] == '\0' ? 0.7f : 0.45f)));
        drawCentredText(pad.label, pad.x, pad.y, size, Fade(kRim, pad.held ? 1.0f : 0.75f));
    }

    void drawArrow(float x, float y, float angle, float size, Color color)
    {
        Vector2 tip{ x + std::cos(angle) * size, y + std::sin(angle) * size };
        Vector2 left{ x + std::cos(angle + 2.4f) * size * 0.7f, y + std::sin(angle + 2.4f) * size * 0.7f };
        Vector2 right{ x + std::cos(angle - 2.4f) * size * 0.7f, y + std::sin(angle - 2.4f) * size * 0.7f };
        DrawTriangle(tip, right, left, color);
    }
}

void drawTouchControls(const TouchControls& touch)
{
    if (!touch.isVisible())
    {
        return;
    }
    float radius = touch.getStickRadius();
    Vector2 base{ touch.getStickX(), touch.getStickY() };
    bool held = touch.isStickHeld();
    DrawCircleV(base, radius, Fade(kFill, held ? 0.35f : 0.25f));
    DrawRing(base, radius - 2.0f, radius, 0.0f, 360.0f, 48, Fade(kRim, held ? 0.7f : 0.45f));
    if (touch.getLayout() == TouchControls::Layout::Menu)
    {
        // A d-pad's four arrows, the one being pushed lit up
        int direction = touch.getDirection();
        const int directions[4] = { 6, 2, 4, 8 };
        for (int index = 0; index < 4; ++index)
        {
            float angle = index * 1.5707963f;
            bool lit = direction == directions[index];
            drawArrow(base.x + std::cos(angle) * radius * 0.62f, base.y + std::sin(angle) * radius * 0.62f, angle, radius * 0.22f, Fade(kRim, lit ? 0.95f : 0.5f));
        }
    }
    else
    {
        Vector2 knob{ touch.getKnobX(), touch.getKnobY() };
        DrawCircleV(knob, radius * 0.45f, Fade(kRim, held ? 0.6f : 0.35f));
    }

    for (const TouchControls::Pad& pad : touch.getPads())
    {
        drawPad(pad, touch.getLayout());
    }
}
