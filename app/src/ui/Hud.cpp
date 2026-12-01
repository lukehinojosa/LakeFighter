#include "Hud.h"

#include <algorithm>
#include <cmath>

#include "../fighters/Fighter.h"
#include "PixelCanvas.h"

void drawShadowText(const std::string& line, int x, int y, Color color, int size)
{
    DrawText(line.c_str(), x + 1, y + 1, size, Fade(kHudShadow, color.a / 255.0f));
    DrawText(line.c_str(), x, y, size, color);
}

void drawShadowTextWrapped(const std::string& text, int x, int y, int maxWidth, Color color)
{
    std::string line;
    for (char c : text)
    {
        if (!line.empty() && MeasureText((line + c).c_str(), 10) > maxWidth)
        {
            drawShadowText(line, x, y, color);
            y += 12;
            line.clear();
        }
        line += c;
    }
    if (!line.empty())
    {
        drawShadowText(line, x, y, color);
    }
}

void drawShadowTextCentred(const std::string& line, int y, Color color, int size)
{
    drawShadowText(line, (PixelCanvas::WIDTH - MeasureText(line.c_str(), size)) / 2, y, color, size);
}

void drawHealthBar(float x, float y, float width, float ratio, bool fillFromRight, const char* name)
{
    const float height = 7.0f;
    DrawRectangleRec({ x - 1, y - 1, width + 2, height + 2 }, Color{ 30, 22, 40, 255 });
    DrawRectangleRec({ x, y, width, height }, Color{ 120, 30, 30, 255 });
    float fill = std::round(width * std::clamp(ratio, 0.0f, 1.0f));
    float fillX = fillFromRight ? x + width - fill : x;
    DrawRectangleRec({ fillX, y, fill, height }, Color{ 250, 210, 70, 255 });
    DrawRectangleRec({ fillX, y, fill, 1 }, Color{ 255, 240, 160, 255 });
    int nameX = fillFromRight ? (int)x : (int)(x + width - MeasureText(name, 10));
    DrawText(name, nameX + 1, (int)(y + height + 4), 10, Color{ 30, 22, 40, 255 });
    DrawText(name, nameX, (int)(y + height + 3), 10, RAYWHITE);
}

// Lure meter along the bottom; it flashes once a full bar is ready for Lure Frenzy
void drawMeterBar(float x, float y, float width, int meter, bool fillFromRight, int tick)
{
    const float height = 4.0f;
    float ratio = (float)meter / (float)Fighter::METER_MAX;
    DrawRectangleRec({ x - 1, y - 1, width + 2, height + 2 }, Color{ 30, 22, 40, 255 });
    DrawRectangleRec({ x, y, width, height }, Color{ 40, 50, 80, 255 });
    float fill = std::round(width * std::clamp(ratio, 0.0f, 1.0f));
    float fillX = fillFromRight ? x + width - fill : x;
    bool full = meter >= Fighter::METER_MAX;
    Color color = full ? ((tick / 6) % 2 == 0 ? Color{ 255, 170, 80, 255 } : Color{ 255, 236, 200, 255 }) : Color{ 90, 190, 255, 255 };
    DrawRectangleRec({ fillX, y, fill, height }, color);
    const char* label = full ? "LURE READY" : "LURE";
    int labelX = fillFromRight ? (int)(x - 4 - MeasureText(label, 10)) : (int)(x + width + 4);
    DrawText(label, labelX + 1, (int)y - 2, 10, Color{ 30, 22, 40, 255 });
    DrawText(label, labelX, (int)y - 3, 10, full ? color : RAYWHITE);
}
