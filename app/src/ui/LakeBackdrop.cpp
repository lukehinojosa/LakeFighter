#include "LakeBackdrop.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

#include <raylib.h>

#include "PixelCanvas.h"

namespace
{
    const int W = PixelCanvas::WIDTH;
    const int H = PixelCanvas::HEIGHT;
    const int HORIZON_Y = 104; // Where the far shore meets the water
    const float SECTION_WIDTH = 224.0f; // Length of each stretch of sand or rock

    std::uint32_t hash(int x, int y)
    {
        std::uint32_t h = (std::uint32_t)x * 374761393u + (std::uint32_t)y * 668265263u;
        h = (h ^ (h >> 13)) * 1274126177u;
        return h ^ (h >> 16);
    }

    float hashUnit(int x, int y)
    {
        return (float)(hash(x, y) & 0xffff) / 65535.0f;
    }

    // Smooth 1D noise from 0 to 1, used for mountain ridges
    float valueNoise(float x, int seed)
    {
        int cell = (int)std::floor(x);
        float t = x - (float)cell;
        float smooth = t * t * (3.0f - 2.0f * t);
        float a = hashUnit(cell, seed);
        float b = hashUnit(cell + 1, seed);
        return a + (b - a) * smooth;
    }

    float ridge(float x, int seed, float scale)
    {
        float value = valueNoise(x / scale, seed) * 0.6f + valueNoise(x / (scale * 0.4f), seed + 1) * 0.3f;
        return value + valueNoise(x / (scale * 0.15f), seed + 2) * 0.1f;
    }

    Color shade(Color color, float amount)
    {
        return Color{ (unsigned char)(color.r * amount), (unsigned char)(color.g * amount), (unsigned char)(color.b * amount), color.a };
    }

    // Flat colour bands with a one-row checkerboard between them, the way pixel art fakes a gradient
    void drawBands(const Color* colors, const int* starts, int count, int end)
    {
        for (int i = 0; i < count; ++i)
        {
            int top = starts[i];
            int bottom = i + 1 < count ? starts[i + 1] : end;
            DrawRectangle(0, top, W, bottom - top, colors[i]);
            if (i > 0)
            {
                for (int x = 0; x < W; x += 2)
                {
                    DrawPixel(x, top, colors[i - 1]);
                    DrawPixel(x + 1, top - 1, colors[i]);
                }
            }
        }
    }

    void drawSky(float cameraX, float time)
    {
        const Color colors[] = { { 38, 40, 92, 255 },   { 62, 52, 112, 255 },  { 104, 64, 124, 255 }, { 160, 80, 120, 255 },
                                 { 212, 104, 100, 255 }, { 240, 146, 96, 255 }, { 250, 188, 112, 255 }, { 252, 214, 140, 255 } };
        const int starts[] = { 0, 14, 28, 42, 56, 70, 82, 93 };
        drawBands(colors, starts, 8, HORIZON_Y);

        float sunX = 250.0f - cameraX * 0.04f;
        DrawCircle((int)sunX, 90, 14.0f, Color{ 255, 226, 160, 255 });
        DrawCircle((int)sunX, 90, 11.0f, Color{ 255, 240, 196, 255 });

        // Long thin sunset clouds, lit from below
        for (int i = 0; i < 5; ++i)
        {
            float span = (float)W + 160.0f;
            float x = std::fmod(40.0f + i * 97.0f - cameraX * 0.07f + time * (1.0f + i * 0.3f), span);
            if (x < 0.0f)
            {
                x += span;
            }
            x -= 80.0f;
            int y = 20 + (int)(hash(i, 7) % 50);
            int length = 30 + (int)(hash(i, 9) % 40);
            DrawRectangle((int)x, y, length, 2, Color{ 236, 140, 132, 255 });
            DrawRectangle((int)x + 6, y - 1, length - 14, 1, Color{ 196, 108, 128, 255 });
            DrawRectangle((int)x + 3, y + 2, length - 8, 1, Color{ 252, 186, 140, 255 });
        }
    }

    void drawMountains(float cameraX)
    {
        // The high peaks, hazy and far, then the darker foothills in front
        for (int x = 0; x < W; ++x)
        {
            float farX = (float)x + cameraX * 0.12f;
            int height = 8 + (int)(ridge(farX, 11, 90.0f) * 30.0f);
            DrawRectangle(x, HORIZON_Y - height, 1, height, Color{ 112, 78, 124, 255 });
            DrawPixel(x, HORIZON_Y - height, Color{ 150, 96, 132, 255 });
        }
        for (int x = 0; x < W; ++x)
        {
            float nearX = (float)x + cameraX * 0.2f;
            int height = 3 + (int)(ridge(nearX, 23, 60.0f) * 13.0f);
            DrawRectangle(x, HORIZON_Y - height, 1, height, Color{ 74, 54, 94, 255 });
        }
    }

    // The New York shore: a dark strip of land with Plattsburgh's buildings and lights, and a smaller town beyond
    void drawFarShore(float cameraX, float time)
    {
        float offset = cameraX * 0.25f;
        DrawRectangle(0, HORIZON_Y - 2, W, 3, Color{ 52, 40, 72, 255 });

        struct Town
        {
            float x;
            int buildings;
            int seed;
        };
        const Town towns[] = { { 150.0f, 16, 3 }, { 330.0f, 6, 5 }, { 470.0f, 9, 8 } };
        for (const Town& town : towns)
        {
            int x = (int)(town.x - offset);
            for (int b = 0; b < town.buildings; ++b)
            {
                int width = 2 + (int)(hash(b, town.seed) % 4);
                int height = 2 + (int)(hash(b, town.seed + 1) % 6);
                if (b == town.buildings / 2 && town.seed == 3)
                {
                    height = 11; // A tall stack on the Plattsburgh waterfront
                    width = 1;
                }
                DrawRectangle(x, HORIZON_Y - 2 - height, width, height, Color{ 44, 34, 60, 255 });
                if (hash(b, town.seed + 2) % 3 == 0)
                {
                    bool twinkle = hash(b + (int)(time * 2.0f), town.seed) % 9 != 0;
                    DrawPixel(x + width / 2, HORIZON_Y - 2 - height / 2, twinkle ? Color{ 255, 214, 130, 255 } : Color{ 160, 120, 90, 255 });
                }
                x += width + 1;
            }
        }
    }

    void drawLake(float cameraX, float time)
    {
        const Color colors[] = { { 196, 128, 128, 255 }, { 150, 104, 132, 255 }, { 104, 88, 132, 255 }, { 70, 78, 124, 255 }, { 54, 74, 118, 255 } };
        const int starts[] = { HORIZON_Y + 1, 110, 119, 131, 145 };
        drawBands(colors, starts, 5, LakeBackdrop::SHORE_Y + 4);

        // The sun's glitter path, widening toward the viewer
        float sunX = 250.0f - cameraX * 0.04f;
        for (int y = HORIZON_Y + 2; y < LakeBackdrop::SHORE_Y; y += 2)
        {
            float depth = (float)(y - HORIZON_Y) / (float)(LakeBackdrop::SHORE_Y - HORIZON_Y);
            int halfWidth = 3 + (int)(depth * 26.0f);
            for (int dash = 0; dash < 3; ++dash)
            {
                std::uint32_t h = hash(y * 3 + dash, (int)(time * 6.0f));
                int x = (int)sunX - halfWidth + (int)(h % (std::uint32_t)(halfWidth * 2 + 1));
                int length = 1 + (int)(depth * 4.0f);
                DrawRectangle(x, y, length, 1, Color{ 255, 220, 160, 255 });
            }
        }

        // Light ripples drifting across the open water
        for (int i = 0; i < 40; ++i)
        {
            int y = HORIZON_Y + 4 + (int)(hash(i, 31) % (LakeBackdrop::SHORE_Y - HORIZON_Y - 6));
            float depth = (float)(y - HORIZON_Y) / (float)(LakeBackdrop::SHORE_Y - HORIZON_Y);
            float span = (float)W + 20.0f;
            float x = std::fmod((float)(hash(i, 37) % 400) - cameraX * (0.3f + depth * 0.5f) + time * 3.0f, span);
            if (x < 0.0f)
            {
                x += span;
            }
            DrawRectangle((int)x - 10, y, 2 + (int)(depth * 5.0f), 1, Fade(Color{ 200, 170, 190, 255 }, 0.5f));
        }

        // A sailboat out on the lake
        float boatX = std::fmod(420.0f - cameraX * 0.3f - time * 1.5f, (float)W + 400.0f);
        if (boatX < -20.0f)
        {
            boatX += (float)W + 400.0f;
        }
        int bx = (int)boatX;
        DrawRectangle(bx - 3, 117, 7, 1, Color{ 40, 30, 50, 255 });
        DrawTriangle({ (float)bx, 109.0f }, { (float)bx, 116.0f }, { (float)bx + 4.0f, 116.0f }, Color{ 250, 230, 210, 255 });
        DrawTriangle({ (float)bx - 1.0f, 111.0f }, { (float)bx - 3.0f, 116.0f }, { (float)bx - 1.0f, 116.0f }, Color{ 230, 200, 190, 255 });
    }

    // The beach is a flat floor seen in perspective, measured in ground units that equal one pixel on the row the
    // fighters stand on. Rows nearer the water show more ground per pixel and scroll slower.
    const float FEET_DEPTH = (float)(LakeBackdrop::FEET_Y - HORIZON_Y);
    const float DEPTH_SCALE = FEET_DEPTH * FEET_DEPTH;

    // How much bigger things look on this canvas row than on the fighters' row
    float rowScale(float y)
    {
        return (y - (float)HORIZON_Y) / FEET_DEPTH;
    }

    // Distance into the scene of the ground seen at this canvas row
    float rowDepth(float y)
    {
        return DEPTH_SCALE / (y - (float)HORIZON_Y);
    }

    float depthRow(float depth)
    {
        return (float)HORIZON_Y + DEPTH_SCALE / depth;
    }

    float groundX(float screenX, float y, float cameraX)
    {
        return cameraX + W / 2.0f + (screenX - W / 2.0f) / rowScale(y);
    }

    // Each row of the beach slides by whole pixels at its own rate; texture and stones on a row share this shift so
    // they never slip against each other
    int rowShift(int row, float cameraX)
    {
        return (int)std::lround((cameraX + W / 2.0f) * rowScale((float)row + 0.5f));
    }

    int groundToScreenX(float x, int row, float cameraX)
    {
        return (int)std::lround(W / 2.0f + x * rowScale((float)row + 0.5f)) - rowShift(row, cameraX);
    }

    Color mixColor(Color a, Color b, float t)
    {
        return Color{ (unsigned char)(a.r + (b.r - a.r) * t), (unsigned char)(a.g + (b.g - a.g) * t),
                      (unsigned char)(a.b + (b.b - a.b) * t), 255 };
    }

    // groundX decides sand or rock; textureX picks the speck, and moves with the row so the texture doesn't shimmer
    Color beachColor(float groundX, int textureX, int y)
    {
        int depthCell = (int)std::floor(rowDepth((float)y + 0.5f));
        bool rock = LakeBackdrop::isRockAt(groundX + (float)((int)(hash(depthCell, (int)(groundX / SECTION_WIDTH)) % 13) - 6));
        std::uint32_t speck = hash(textureX, y) % 100;
        Color base;
        if (rock)
        {
            base = Color{ 118, 108, 100, 255 };
            if (speck < 12)
            {
                base = Color{ 96, 88, 82, 255 };
            }
            else if (speck < 18)
            {
                base = Color{ 140, 130, 118, 255 };
            }
        }
        else
        {
            base = Color{ 214, 186, 138, 255 };
            if (speck < 8)
            {
                base = Color{ 188, 160, 116, 255 };
            }
            else if (speck < 13)
            {
                base = Color{ 234, 212, 168, 255 };
            }
        }

        // Farther ground fades toward the colour of the evening air, nearer ground is a little darker
        float nearness = (float)(y - LakeBackdrop::SHORE_Y) / (float)(H - LakeBackdrop::SHORE_Y);
        float haze = (1.0f - nearness) * (1.0f - nearness) * 0.35f;
        return shade(mixColor(base, Color{ 214, 170, 160, 255 }, haze), 0.94f + nearness * 0.08f);
    }

    struct Stone
    {
        float groundX;
        int row;
        float rx;
        float ry;
        Color color;
    };

    // Each row of the stone sits on that row's own shift, so its edges never slip against the ground around it
    void drawStone(const Stone& stone, float cameraX)
    {
        int halfRows = std::max(0, (int)std::floor(stone.ry));
        for (int dy = -halfRows; dy <= halfRows; ++dy)
        {
            int row = stone.row + dy;
            float t = (float)dy / ((float)halfRows + 0.5f);
            int halfWidth = (int)std::lround(std::max(1.0f, stone.rx) * std::sqrt(1.0f - t * t));
            int center = groundToScreenX(stone.groundX, row, cameraX);
            DrawRectangle(center - halfWidth, row, halfWidth * 2 + 1, 1, stone.color);
            if (dy == -halfRows && stone.rx >= 2.0f)
            {
                DrawPixel(center - 1, row, Color{ 196, 186, 170, 255 });
            }
        }
        if (stone.rx >= 2.0f)
        {
            int row = stone.row + halfRows + 1;
            int center = groundToScreenX(stone.groundX, row, cameraX);
            int halfWidth = (int)stone.rx - 1;
            DrawRectangle(center - halfWidth, row, halfWidth * 2 + 1, 1, Color{ 80, 74, 70, 255 });
        }
    }

    void drawBeach(float cameraX, float time)
    {
        for (int x = 0; x < W; ++x)
        {
            // The waterline creeps up and back as small waves come in
            float shoreX = groundX((float)x + 0.5f, (float)LakeBackdrop::SHORE_Y, cameraX);
            int shore = LakeBackdrop::SHORE_Y + (int)std::lround(1.5f * std::sin(shoreX * 0.045f + time * 1.3f) + std::sin(shoreX * 0.11f - time * 0.7f));
            for (int y = shore; y < H; ++y)
            {
                float row = (float)y + 0.5f;
                Color color = beachColor(groundX((float)x + 0.5f, row, cameraX), x + rowShift(y, cameraX), y);
                if (y < shore + 3)
                {
                    color = shade(color, 0.78f); // Wet sand at the water's edge
                }
                DrawPixel(x, y, color);
            }
            DrawPixel(x, shore - 1, Color{ 240, 236, 226, 255 });
            if (hash((int)shoreX, (int)(time * 4.0f)) % 3 == 0)
            {
                DrawPixel(x, shore - 2, Color{ 220, 222, 230, 255 });
            }
        }

        // Stones laid out on a grid of ground cells, drawn from the water's edge forward so nearer ones overlap
        const float cellWidth = 9.0f;
        const float cellDepth = 5.0f;
        float farDepth = rowDepth((float)LakeBackdrop::SHORE_Y + 4.0f);
        float nearDepth = rowDepth((float)H + 3.0f);
        float leftX = groundX(0.0f, (float)LakeBackdrop::SHORE_Y + 4.0f, cameraX) - cellWidth;
        float rightX = groundX((float)W, (float)LakeBackdrop::SHORE_Y + 4.0f, cameraX) + cellWidth;
        for (int cz = (int)(farDepth / cellDepth); cz >= (int)(nearDepth / cellDepth); --cz)
        {
            for (int cx = (int)std::floor(leftX / cellWidth); cx <= (int)std::ceil(rightX / cellWidth); ++cx)
            {
                float stoneX = cx * cellWidth + (float)(hash(cx, cz) % 5);
                float stoneDepth = cz * cellDepth + (float)(hash(cx, cz + 9) % 3);
                bool rock = LakeBackdrop::isRockAt(stoneX);
                // Cobbles cover the rocky stretches; the sand only has the odd pebble
                if (rock ? hash(cx, cz + 50) % 4 == 0 : hash(cx, cz + 50) % 11 != 0)
                {
                    continue;
                }
                int row = (int)std::lround(depthRow(stoneDepth));
                if (row < LakeBackdrop::SHORE_Y + 4 || row > H + 2)
                {
                    continue;
                }
                float y = (float)row;
                float scale = rowScale(y);
                Stone stone;
                stone.groundX = stoneX;
                stone.row = row;
                if (rock)
                {
                    std::uint32_t tone = hash(cx, cz + 7) % 3;
                    stone.color = tone == 0 ? Color{ 150, 140, 128, 255 } : (tone == 1 ? Color{ 128, 120, 112, 255 } : Color{ 104, 98, 94, 255 });
                    stone.rx = (2.5f + (float)(hash(cx, cz + 3) % 3)) * scale;
                    stone.ry = (1.6f + (float)(hash(cx, cz + 4) % 2)) * scale * scale;
                }
                else
                {
                    stone.color = Color{ 170, 146, 112, 255 };
                    stone.rx = 1.3f * scale;
                    stone.ry = 0.8f * scale * scale;
                }
                float nearness = (y - (float)LakeBackdrop::SHORE_Y) / (float)(H - LakeBackdrop::SHORE_Y);
                stone.color = mixColor(stone.color, Color{ 214, 170, 160, 255 }, (1.0f - nearness) * (1.0f - nearness) * 0.35f);
                drawStone(stone, cameraX);
            }
        }
    }
}

namespace LakeBackdrop
{
    bool isRockAt(float worldX)
    {
        int section = (int)std::floor(worldX / SECTION_WIDTH);
        if (section <= 0)
        {
            return false;
        }
        int rockTenths = std::clamp(1 + section / 3, 1, 8); // Rock gets more common further along the shore
        return (int)(hash(section, 101) % 10) < rockTenths;
    }

    void draw(float cameraX, float time)
    {
        // A camera between pixels makes the beach texture and the cobbles round differently and slip apart
        cameraX = std::floor(cameraX);
        drawSky(cameraX, time);
        drawMountains(cameraX);
        drawFarShore(cameraX, time);
        drawLake(cameraX, time);
        drawBeach(cameraX, time);
    }
}
