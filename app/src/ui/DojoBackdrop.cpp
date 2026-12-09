#include "DojoBackdrop.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

#include <raylib.h>

#include "FighterView.h"
#include "PixelCanvas.h"

namespace
{
    using DojoBackdrop::EYE_Y;
    using DojoBackdrop::WALL_BASE_Y;
    using DojoBackdrop::WALL_TOP_Y;

    const int W = PixelCanvas::WIDTH;
    const int H = PixelCanvas::HEIGHT;
    const float FEET_Y = StageView::FLOOR_Y;
    const float FEET_DEPTH = FEET_Y - (float)EYE_Y;
    const float WALL_SCALE = ((float)WALL_BASE_Y - (float)EYE_Y) / FEET_DEPTH; // How far the back wall moves per pixel the fighters move
    const float MIRROR_SCALE = WALL_SCALE * 0.55f; // The room seen in the mirror is twice as far away, so it moves slower

    const Color kCeiling{ 230, 229, 220, 255 };
    const Color kCeilingSeam{ 212, 211, 203, 255 };
    const Color kLight{ 255, 253, 240, 255 };
    const Color kLightGlow{ 244, 243, 232, 255 };
    const Color kLightHousing{ 188, 188, 182, 255 };
    const Color kWhiteWall{ 221, 219, 206, 255 };
    const Color kWhiteWallShade{ 205, 203, 191, 255 };
    const Color kGreyWall{ 112, 114, 117, 255 };
    const Color kGreyWallShade{ 98, 100, 103, 255 };
    const Color kBaseboard{ 46, 44, 48, 255 };
    const Color kFrame{ 238, 238, 232, 255 };
    const Color kFrameShade{ 160, 164, 168, 255 };
    const Color kGlass{ 150, 188, 226, 255 };
    const Color kBlind{ 196, 214, 232, 255 };
    const Color kDoor{ 52, 50, 56, 255 };
    const Color kDoorFrame{ 146, 146, 148, 255 };
    const Color kMirrorWall{ 196, 199, 194, 255 };
    const Color kMirrorWindow{ 186, 216, 240, 255 };
    const Color kMirrorFloor{ 196, 166, 124, 255 };
    const Color kMirrorSeam{ 140, 150, 156, 255 };
    const Color kMirrorShine{ 226, 232, 232, 255 };
    const Color kFloorSeam{ 176, 138, 96, 255 };
    const Color kWoods[4] = { Color{ 218, 182, 130, 255 }, Color{ 210, 173, 121, 255 }, Color{ 224, 190, 140, 255 }, Color{ 205, 167, 117, 255 } };

    std::uint32_t hash(int x, int y)
    {
        std::uint32_t h = (std::uint32_t)x * 374761393u + (std::uint32_t)y * 668265263u;
        h = (h ^ (h >> 13)) * 1274126177u;
        return h ^ (h >> 16);
    }

    Color mix(Color a, Color b, float t)
    {
        return Color{ (unsigned char)(a.r + (b.r - a.r) * t), (unsigned char)(a.g + (b.g - a.g) * t), (unsigned char)(a.b + (b.b - a.b) * t), 255 };
    }

    bool same(Color a, Color b)
    {
        return a.r == b.r && a.g == b.g && a.b == b.b;
    }

    float floorScale(float y)
    {
        return (y - (float)EYE_Y) / FEET_DEPTH;
    }

    float ceilingScale(float y)
    {
        return ((float)EYE_Y - y) / ((float)EYE_Y - (float)WALL_TOP_Y) * WALL_SCALE;
    }

    // Where a world x shows on a row whose ground or ceiling is this much smaller than the fighters' row
    float screenX(float worldX, float scale, float centerX)
    {
        return W / 2.0f + (worldX - centerX) * scale;
    }

    // Everything on the back wall is placed in wall pixels and slides by whole pixels, so its shapes never wobble
    struct WallSpace
    {
        int shift = 0;
        float left = 0.0f; // The first and last wall pixel the camera can ever see
        float span = 0.0f;

        float at(float fraction) const { return left + span * fraction; }
        int toScreen(float u) const { return (int)std::lround(u) - shift; }
    };

    struct Fixture
    {
        float y; // Canvas row
        int thickness;
    };
    const Fixture kFixtures[2] = { Fixture{ 4.0f, 3 }, Fixture{ 14.5f, 2 } };
    const float kFixtureGap = 300.0f;
    const float kFixtureLength = 200.0f;

    void drawCeiling(float centerX)
    {
        DrawRectangle(0, 0, W, WALL_TOP_Y, kCeiling);
        const int rows[2] = { 9, 17 };
        for (int row : rows)
        {
            DrawRectangle(0, row, W, 1, kCeilingSeam);
        }
        // Tile seams running away from the viewer close in toward the wall
        for (int y = 0; y < WALL_TOP_Y; ++y)
        {
            float scale = ceilingScale((float)y + 0.5f);
            float firstX = centerX - (W / 2.0f) / scale;
            for (int tile = (int)std::floor(firstX / 120.0f); tile * 120.0f < centerX + (W / 2.0f) / scale; ++tile)
            {
                DrawPixel((int)std::lround(screenX(tile * 120.0f, scale, centerX)), y, kCeilingSeam);
            }
        }
        for (const Fixture& fixture : kFixtures)
        {
            float scale = ceilingScale(fixture.y);
            int top = (int)fixture.y - fixture.thickness / 2;
            for (int index = (int)std::floor((centerX - W / scale) / kFixtureGap); index * kFixtureGap < centerX + W / scale; ++index)
            {
                int x0 = (int)std::lround(screenX(index * kFixtureGap, scale, centerX));
                int x1 = (int)std::lround(screenX(index * kFixtureGap + kFixtureLength, scale, centerX));
                DrawRectangle(x0 - 1, top - 1, x1 - x0 + 2, fixture.thickness + 2, kLightHousing);
                DrawRectangle(x0 - 3, top + fixture.thickness + 1, x1 - x0 + 6, 1, kLightGlow);
                DrawRectangle(x0, top, x1 - x0, fixture.thickness, kLight);
            }
        }
        DrawRectangle(0, WALL_TOP_Y - 1, W, 1, kCeilingSeam);
    }

    void drawWindow(int x, int top, int width, int height)
    {
        DrawRectangle(x - 2, top - 2, width + 4, height + 4, kFrame);
        DrawRectangle(x, top, width, height, kGlass);
        for (int y = top + 1; y < top + height; y += 3)
        {
            DrawRectangle(x, y, width, 1, kBlind);
        }
        DrawRectangle(x - 3, top + height + 2, width + 6, 1, kFrameShade);
    }

    void drawWhiteboard(int x, int top)
    {
        const int width = 96;
        const int height = 30;
        DrawRectangle(x - 1, top - 1, width + 2, height + 2, kFrameShade);
        DrawRectangle(x, top, width, height, Color{ 246, 247, 245, 255 });
        DrawRectangle(x + 8, top + 7, 30, 1, Color{ 218, 222, 228, 255 }); // Old marker, half wiped
        DrawRectangle(x + 12, top + 11, 20, 1, Color{ 222, 226, 232, 255 });
        DrawRectangle(x + 60, top + 18, 22, 1, Color{ 228, 222, 222, 255 });
        DrawRectangle(x + 2, top + height + 1, width - 4, 2, kFrameShade); // Marker tray
        DrawRectangle(x + 10, top + height, 5, 1, Color{ 40, 70, 160, 255 });
        DrawRectangle(x + 17, top + height, 5, 1, Color{ 170, 40, 40, 255 });
    }

    void drawDoor(int x)
    {
        const int width = 28;
        int top = 50;
        DrawRectangle(x - 2, top - 2, width + 4, WALL_BASE_Y - top + 2, kDoorFrame);
        DrawRectangle(x, top, width, WALL_BASE_Y - top, kDoor);
        DrawRectangle(x + 4, top + 6, 3, 18, Color{ 104, 116, 128, 255 }); // The narrow window
        DrawRectangle(x + width - 5, top + 30, 2, 4, Color{ 170, 170, 170, 255 }); // Handle
        DrawRectangle(x + width + 6, top + 16, 4, 6, Color{ 196, 40, 40, 255 }); // Fire alarm
        DrawRectangle(x + width + 7, top + 18, 2, 2, kFrame);
        DrawRectangle(x + width + 7, top + 34, 3, 5, kFrame); // Light switch
    }

    void drawFan(int x, float time)
    {
        int headY = 78;
        DrawEllipse(x, WALL_BASE_Y + 1, 7.0f, 2.0f, Color{ 120, 120, 124, 255 }); // Base, on the floor by the wall
        DrawEllipse(x, WALL_BASE_Y, 7.0f, 2.0f, Color{ 220, 220, 216, 255 });
        DrawRectangle(x - 1, headY + 6, 2, WALL_BASE_Y - headY - 6, Color{ 208, 208, 204, 255 });
        DrawCircle(x, headY, 9.0f, Color{ 214, 214, 210, 255 });
        DrawCircle(x, headY, 8.0f, Color{ 236, 236, 232, 255 });
        float angle = time * 7.0f;
        for (int blade = 0; blade < 3; ++blade)
        {
            float a = angle + blade * 2.0944f;
            Vector2 tip{ x + std::cos(a) * 6.0f, headY + std::sin(a) * 6.0f };
            DrawLineEx(Vector2{ (float)x, (float)headY }, tip, 2.0f, Color{ 196, 198, 200, 255 });
        }
        DrawCircleLines(x, headY, 6.0f, Color{ 180, 182, 186, 255 });
        DrawCircleLines(x, headY, 8.0f, Color{ 170, 172, 176, 255 });
        DrawCircle(x, headY, 1.5f, Color{ 150, 152, 156, 255 });
    }

    // Draws a rectangle cut to the mirror's sides
    void drawClipped(int x, int y, int width, int height, int clipLeft, int clipRight, Color color)
    {
        int left = std::max(x, clipLeft);
        int right = std::min(x + width, clipRight);
        if (right > left)
        {
            DrawRectangle(left, y, right - left, height, color);
        }
    }

    void drawMirror(const WallSpace& wall, float centerX, int left, int right)
    {
        const int top = 54;
        const int bottom = WALL_BASE_Y - 4;
        DrawRectangle(left - 1, top - 1, right - left + 2, bottom - top + 2, Color{ 176, 180, 182, 255 }); // Aluminium edge
        DrawRectangle(left, top, right - left, bottom - top, kMirrorWall);

        // The room behind the viewer: tall windows and the floor running up to them
        int shift = (int)std::lround(centerX * MIRROR_SCALE) - W / 2;
        const float gap = 64.0f;
        for (int index = (int)std::floor((left + shift) / gap) - 1; index * gap < right + shift + gap; ++index)
        {
            int x = (int)(index * gap) - shift;
            drawClipped(x - 1, top + 5, 16, 33, left, right, Color{ 236, 238, 236, 255 });
            drawClipped(x, top + 6, 14, 31, left, right, kMirrorWindow);
            drawClipped(x, top + 20, 14, 1, left, right, Color{ 236, 238, 236, 255 });
        }
        drawClipped(left, bottom - 9, right - left, 9, left, right, kMirrorFloor);
        drawClipped(left, bottom - 9, right - left, 1, left, right, Color{ 60, 58, 62, 255 });
        drawClipped(left, bottom - 5, right - left, 1, left, right, Color{ 186, 156, 116, 255 });

        // Separate panes, each with a streak of shine
        const float pane = 72.0f;
        float firstU = wall.at(0.0f);
        for (float u = firstU; u < wall.at(1.0f); u += pane)
        {
            int x = wall.toScreen(u);
            if (x <= left || x >= right)
            {
                continue;
            }
            DrawRectangle(x, top, 1, bottom - top, kMirrorSeam);
        }
        for (float u = firstU + 20.0f; u < wall.at(1.0f); u += pane)
        {
            int x = wall.toScreen(u);
            for (int y = top; y < bottom; ++y)
            {
                int sx = x + (bottom - y) / 3;
                if (sx > left && sx + 1 < right)
                {
                    DrawPixel(sx, y, kMirrorShine);
                    DrawPixel(sx + 4, y, Fade(kMirrorShine, 0.5f));
                }
            }
        }
        DrawRectangle(left, top, right - left, 1, Color{ 236, 240, 240, 255 });
    }

    WallSpace makeWall(float stageWidth, float centerX)
    {
        WallSpace wall;
        wall.shift = (int)std::lround(centerX * WALL_SCALE) - W / 2;
        wall.left = (W / 2.0f) * WALL_SCALE - W / 2.0f - 8.0f;
        wall.span = (stageWidth - W / 2.0f) * WALL_SCALE + W / 2.0f + 8.0f - wall.left;
        return wall;
    }

    void drawWall(const WallSpace& wall, float centerX)
    {
        int greyStart = wall.toScreen(wall.at(0.47f));
        DrawRectangle(0, WALL_TOP_Y, W, WALL_BASE_Y - WALL_TOP_Y, kWhiteWall);
        DrawRectangle(0, WALL_TOP_Y, W, 2, kWhiteWallShade);
        if (greyStart < W)
        {
            int x = std::max(0, greyStart);
            DrawRectangle(x, WALL_TOP_Y, W - x, WALL_BASE_Y - WALL_TOP_Y, kGreyWall);
            DrawRectangle(x, WALL_TOP_Y, W - x, 2, kGreyWallShade);
            if (greyStart >= 0)
            {
                DrawRectangle(greyStart, WALL_TOP_Y, 1, WALL_BASE_Y - WALL_TOP_Y, kGreyWallShade);
            }
        }

        drawWindow(wall.toScreen(wall.at(0.03f)), 42, 22, 34);
        drawWhiteboard(wall.toScreen(wall.at(0.10f)), 44);
        drawDoor(wall.toScreen(wall.at(0.29f)));
        DrawRectangle(wall.toScreen(wall.at(0.43f)), 98, 3, 4, kFrame); // Outlet
        DrawRectangle(0, WALL_BASE_Y - 3, W, 3, kBaseboard);
        drawMirror(wall, centerX, greyStart + 6, wall.toScreen(wall.at(1.0f)) + 40);
    }

    void drawFloor(float centerX)
    {
        const float stripDepth = 10.0f; // Width of each maple board, in ground units
        const float boardLength = 128.0f;
        for (int y = WALL_BASE_Y; y < H; ++y)
        {
            float row = (float)y + 0.5f;
            float scale = floorScale(row);
            float depth = FEET_DEPTH / scale;
            float nextDepth = FEET_DEPTH / floorScale(row + 1.0f);
            int strip = (int)std::floor(depth / stripDepth);
            bool seam = (int)std::floor(nextDepth / stripDepth) != strip && depth - nextDepth < stripDepth * 0.7f;
            int offset = (int)(hash(strip, 7) % (std::uint32_t)boardLength);

            // A soft shine where each ceiling light reflects, on the floor row as far away as the light
            float shine = 0.0f;
            int reflected = -1;
            for (int index = 0; index < 2; ++index)
            {
                float lightRow = (float)EYE_Y + FEET_DEPTH * ceilingScale(kFixtures[index].y);
                float near = std::fabs(row - lightRow);
                if (near < 2.5f)
                {
                    shine = 0.32f * (1.0f - near / 2.5f);
                    reflected = index;
                }
            }

            int runStart = 0;
            Color runColor{};
            for (int x = 0; x <= W; ++x)
            {
                Color color{};
                if (x < W)
                {
                    float groundX = centerX + ((float)x + 0.5f - W / 2.0f) / scale;
                    float along = (groundX + (float)offset) / boardLength;
                    float nextAlong = (groundX + 1.0f / scale + (float)offset) / boardLength;
                    int board = (int)std::floor(along);
                    color = kWoods[hash(strip, board) % 4];
                    if (seam || (int)std::floor(nextAlong) != board)
                    {
                        color = kFloorSeam;
                    }
                    if (reflected >= 0)
                    {
                        float light = std::fmod(groundX, kFixtureGap);
                        light = light < 0.0f ? light + kFixtureGap : light;
                        if (light < kFixtureLength)
                        {
                            color = mix(color, kLight, shine);
                        }
                    }
                    if (y == WALL_BASE_Y)
                    {
                        color = mix(color, kBaseboard, 0.35f); // The baseboard's shadow
                    }
                }
                if (x == 0)
                {
                    runColor = color;
                }
                if (x == W || !same(color, runColor))
                {
                    DrawRectangle(runStart, y, x - runStart, 1, runColor);
                    runStart = x;
                    runColor = color;
                }
            }
        }
    }
}

namespace DojoBackdrop
{
    void draw(float cameraX, float stageWidth, float time)
    {
        float centerX = cameraX + W / 2.0f;
        WallSpace wall = makeWall(stageWidth, centerX);
        drawCeiling(centerX);
        drawWall(wall, centerX);
        drawFloor(centerX);
        drawFan(wall.toScreen(wall.at(0.38f)), time); // Stands on the floor, so it goes over it
    }
}
