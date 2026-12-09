#include "PixelCanvas.h"

#include <algorithm>
#include <cmath>

void PixelCanvas::load()
{
    if (mLoaded)
    {
        return;
    }
    mTarget = LoadRenderTexture(WIDTH, HEIGHT);
    SetTextureFilter(mTarget.texture, TEXTURE_FILTER_POINT);
    mLoaded = true;
}

void PixelCanvas::unload()
{
    if (mLoaded)
    {
        UnloadRenderTexture(mTarget);
        mLoaded = false;
    }
}

void PixelCanvas::begin() const
{
    BeginTextureMode(mTarget);
    ClearBackground(BLACK);
}

void PixelCanvas::end() const
{
    EndTextureMode();
}

Rectangle PixelCanvas::getScreenRect() const
{
    float fit = std::min((float)GetScreenWidth() / WIDTH, (float)GetScreenHeight() / HEIGHT);
    // Whole-number scaling keeps every pixel the same size, but a phone's screen would be left mostly empty at 1x
    float scale = fit >= 2.0f ? std::floor(fit) : fit;
    float width = WIDTH * scale;
    float height = HEIGHT * scale;
    float top = (GetScreenHeight() - height) / 2;
    if (GetScreenHeight() > GetScreenWidth())
    {
        top = std::max(0.0f, (GetScreenHeight() * 0.6f - height) / 2); // A phone held upright keeps the bottom for the thumbs
    }
    return Rectangle{ std::floor((GetScreenWidth() - width) / 2), std::floor(top), width, height };
}

Vector2 PixelCanvas::toCanvas(Vector2 windowPoint) const
{
    Rectangle rect = getScreenRect();
    return Vector2{ (windowPoint.x - rect.x) * WIDTH / rect.width, (windowPoint.y - rect.y) * HEIGHT / rect.height };
}

void PixelCanvas::present() const
{
    if (!mLoaded)
    {
        return;
    }
    Rectangle source{ 0.0f, 0.0f, (float)WIDTH, -(float)HEIGHT }; // Render textures are stored upside down
    DrawTexturePro(mTarget.texture, source, getScreenRect(), { 0.0f, 0.0f }, 0.0f, WHITE);
}
