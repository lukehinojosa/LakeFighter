#include "PartyView.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iterator>

#include <raylib.h>
#include <rlgl.h>

#include "../ending/Dance.h"
#include "LakeBackdrop.h"
#include "PixelCanvas.h"
#include "ResearcherView.h"

namespace
{
    const int W = PixelCanvas::WIDTH;
    const int H = PixelCanvas::HEIGHT;
    const int kSurfaceY = -190; // Where the top of the water is, once down at the party
    const float kSinkDistance = 230.0f;
    const int kBedY = 150;

    enum class Wear
    {
        None,
        Lure,
        Hat,
        Shades,
        Bow,
        Headphones
    };

    struct Dancer
    {
        float x;
        float y; // Where they stand
        float size;
        float width; // Half of the shell's
        float height;
        float taper; // How pointed the shell is at the top
        Color shell;
        Color band;
        bool rays;
        Wear wear;
    };

    // Back row first, so the front row draws over it
    const Dancer kDancers[] = {
        { 80.0f, 170.0f, 0.85f, 10.0f, 18.0f, 0.1f, { 84, 72, 66, 255 }, { 112, 96, 82, 255 }, false, Wear::Headphones }, // Eastern elliptio
        { 155.0f, 168.0f, 0.85f, 13.0f, 15.0f, 0.25f, { 208, 186, 112, 255 }, { 182, 156, 84, 255 }, true, Wear::Bow }, // Fragile papershell
        { 229.0f, 168.0f, 0.85f, 9.0f, 21.0f, 0.1f, { 58, 54, 62, 255 }, { 84, 78, 84, 255 }, false, Wear::Hat }, // Black sandshell
        { 304.0f, 170.0f, 0.85f, 12.0f, 17.0f, 0.15f, { 134, 124, 74, 255 }, { 104, 96, 58, 255 }, true, Wear::Shades }, // Fluted-shell
        { 42.0f, 198.0f, 1.0f, 15.0f, 17.0f, 0.2f, { 152, 104, 112, 255 }, { 204, 136, 152, 255 }, false, Wear::Bow }, // Pink heelsplitter
        { 117.0f, 199.0f, 1.0f, 12.0f, 18.0f, 0.15f, { 116, 148, 84, 255 }, { 88, 118, 66, 255 }, true, Wear::Hat }, // Eastern floater
        { 192.0f, 200.0f, 1.15f, 13.0f, 19.0f, 0.2f, { 190, 160, 78, 255 }, { 104, 92, 44, 255 }, true, Wear::Lure }, // Eastern lampmussel
        { 267.0f, 199.0f, 1.0f, 16.0f, 17.0f, 0.3f, { 224, 186, 118, 255 }, { 194, 150, 86, 255 }, false, Wear::Shades }, // Pocketbook
        { 342.0f, 198.0f, 1.0f, 14.0f, 20.0f, 0.1f, { 92, 122, 112, 255 }, { 70, 98, 92, 255 }, false, Wear::Headphones }, // Giant floater
    };

    const Color kLights[] = { { 255, 110, 150, 255 }, { 255, 200, 90, 255 }, { 110, 230, 190, 255 }, { 130, 170, 255, 255 }, { 220, 130, 255, 255 } };
    const Color kFlesh{ 240, 168, 150, 255 };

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

    Color mix(Color a, Color b, float t)
    {
        t = std::clamp(t, 0.0f, 1.0f);
        return Color{ (unsigned char)(a.r + (b.r - a.r) * t), (unsigned char)(a.g + (b.g - a.g) * t), (unsigned char)(a.b + (b.b - a.b) * t), 255 };
    }

    Color shade(Color color, float amount)
    {
        return Color{ (unsigned char)(color.r * amount), (unsigned char)(color.g * amount), (unsigned char)(color.b * amount), color.a };
    }

    float wrap(float value, float size)
    {
        float left = std::fmod(value, size);
        return left < 0.0f ? left + size : left;
    }

    // 1 on the beat, dying away before the next
    float pulse(const PartyFrame& frame)
    {
        return std::exp(-wrap((float)std::fmod(frame.beat, 4096.0), 1.0f) * 3.5f) * frame.energy;
    }

    const Color& lightAt(int index)
    {
        return kLights[(index % (int)std::size(kLights) + (int)std::size(kLights)) % (int)std::size(kLights)];
    }

    void drawQuad(Vector2 a, Vector2 b, Vector2 c, Vector2 d, Color color)
    {
        DrawTriangle(a, b, c, color);
        DrawTriangle(a, c, d, color);
    }

    void drawWater(const PartyFrame& frame)
    {
        const Color sunset{ 250, 176, 124, 255 };
        const Color shallow{ 62, 150, 160, 255 };
        const Color middle{ 24, 88, 122, 255 };
        const Color deep{ 16, 44, 84, 255 };
        const int bandHeight = 18;
        DrawRectangle(0, kSurfaceY - 60, W, 70, sunset);
        for (int y = kSurfaceY; y < H; y += bandHeight)
        {
            float depth = (float)(y - kSurfaceY) / (float)(H - kSurfaceY);
            Color color = depth < 0.12f ? mix(sunset, shallow, depth / 0.12f) : depth < 0.5f ? mix(shallow, middle, (depth - 0.12f) / 0.38f) : mix(middle, deep, (depth - 0.5f) / 0.5f);
            DrawRectangle(0, y, W, bandHeight, color);
            for (int x = (y / bandHeight) % 2 == 0 ? 0 : 1; x < W; x += 2)
            {
                DrawPixel(x, y - 1, color); // Dithers the bands together
            }
        }
        for (int x = 0; x < W; x += 4)
        {
            int ripple = (int)std::lround(2.0f * std::sin(x * 0.07f + frame.time * 2.0f) + 1.5f * std::sin(x * 0.17f - frame.time * 1.3f));
            DrawRectangle(x, kSurfaceY - 60, 4, 60 + ripple, Color{ 255, 214, 150, 255 });
            DrawRectangle(x, kSurfaceY + ripple, 4, 2, Color{ 255, 244, 214, 255 });
        }

        // Sunlight slanting down
        for (int ray = 0; ray < 6; ++ray)
        {
            float top = 20.0f + ray * 68.0f + 10.0f * std::sin(frame.time * 0.3f + ray * 1.7f);
            float width = 12.0f + 10.0f * hashUnit(ray, 4);
            float alpha = 0.05f + 0.02f * std::sin(frame.time * 0.7f + ray * 2.1f) + 0.03f * pulse(frame);
            drawQuad({ top, (float)kSurfaceY }, { top - 70.0f, (float)kBedY + 30.0f }, { top - 70.0f + width * 2.4f, (float)kBedY + 30.0f },
                     { top + width, (float)kSurfaceY }, Fade(Color{ 255, 240, 190, 255 }, alpha));
        }
    }

    // The lake's monster, gliding by in the distance now and then
    void drawChamp(const PartyFrame& frame)
    {
        const float lap = 46.0f;
        float x = std::round(-110.0f + wrap(frame.time + 18.0f, lap) * 16.0f);
        if (x > (float)W + 110.0f)
        {
            return;
        }
        const Color body{ 38, 102, 128, 255 };
        float sway = std::sin(frame.time * 1.6f);
        for (int hump = 0; hump < 4; ++hump)
        {
            float bob = 3.0f * std::sin(frame.time * 2.0f - hump * 0.9f);
            DrawEllipse((int)(x - hump * 19.0f), (int)std::lround(122.0f + bob), 14.0f - hump * 2.0f, 9.0f - hump * 1.5f, body);
        }
        Vector2 last{ x + 4.0f, 118.0f };
        for (int part = 1; part <= 8; ++part)
        {
            float t = (float)part / 8.0f;
            Vector2 next{ x + 4.0f + 20.0f * std::sin(t * 1.5f) + sway * 2.0f * t, 118.0f - 40.0f * t };
            DrawLineEx(last, next, 8.0f - 3.0f * t, body);
            last = next;
        }
        DrawEllipse((int)last.x + 4, (int)last.y, 8.0f, 4.0f, body);
        DrawRectangle((int)last.x + 5, (int)last.y - 2, 2, 1, Color{ 190, 230, 230, 255 });
        DrawTriangle({ last.x + 1.0f, last.y - 11.0f }, { last.x - 2.0f, last.y - 3.0f }, { last.x + 4.0f, last.y - 3.0f }, Color{ 190, 110, 150, 255 });
        for (int side : { 0, 1 })
        {
            float paddle = 5.0f * std::sin(frame.time * 2.4f + side * 2.0f);
            DrawLineEx({ x - side * 26.0f, 126.0f }, { x - 8.0f - side * 26.0f, 138.0f + paddle }, 4.0f, body);
        }
    }

    void drawPerch(const PartyFrame& frame)
    {
        for (int fish = 0; fish < 7; ++fish)
        {
            float speed = 22.0f + 5.0f * hashUnit(fish, 2);
            float x = std::round(W + 30.0f - wrap(frame.time * speed + fish * 17.0f + 100.0f, (float)W + 180.0f));
            float y = std::round(112.0f + (float)(fish * 13 % 31) + 3.0f * std::sin(frame.time * 2.0f + fish));
            float tail = std::sin(frame.time * 9.0f + fish) > 0.0f ? 1.0f : -1.0f;
            DrawTriangle({ x + 5.0f, y }, { x + 10.0f, y + 3.0f + tail }, { x + 10.0f, y - 3.0f + tail }, Color{ 214, 140, 60, 255 });
            DrawEllipse((int)x, (int)y, 6.0f, 3.0f, Color{ 206, 186, 84, 255 });
            for (int bar = 0; bar < 3; ++bar)
            {
                DrawRectangle((int)x - 2 + bar * 3, (int)y - 2, 1, 3, Color{ 92, 104, 52, 255 });
            }
            DrawPixel((int)x - 4, (int)y - 1, BLACK);
        }
    }

    void drawWeeds(const PartyFrame& frame, bool front)
    {
        for (int weed = 0; weed < (front ? 6 : 22); ++weed)
        {
            int seed = weed + (front ? 100 : 0);
            float x = front ? (weed < 3 ? 2.0f + weed * 7.0f : (float)W - 2.0f - (weed - 3) * 7.0f) : weed * 18.0f + 8.0f * hashUnit(seed, 1);
            float bottom = front ? (float)H : kBedY + 8.0f;
            float height = (front ? 46.0f : 24.0f) + 26.0f * hashUnit(seed, 2);
            Color color = front ? Color{ 26, 92, 74, 255 } : mix(Color{ 26, 96, 92, 255 }, Color{ 40, 120, 92, 255 }, hashUnit(seed, 3));
            float swing = std::sin((float)std::fmod(frame.beat, 4096.0) * PI / 2.0f + x * 0.02f) * (3.0f + 5.0f * frame.energy);
            Vector2 last{ x, bottom };
            for (int part = 1; part <= 6; ++part)
            {
                float t = (float)part / 6.0f;
                Vector2 next{ x + swing * t * t + 2.0f * std::sin(t * 5.0f + frame.time + seed), bottom - height * t };
                DrawLineEx(last, next, front ? 4.0f - 2.0f * t : 2.0f, color);
                last = next;
            }
        }
    }

    void drawBed(const PartyFrame& frame)
    {
        const Color far{ 62, 98, 112, 255 };
        const Color near{ 132, 128, 112, 255 };
        for (int x = 0; x < W; x += 2)
        {
            int rise = (int)(6.0f * std::sin(x * 0.021f) + 4.0f * std::sin(x * 0.05f + 2.0f));
            DrawRectangle(x, kBedY - 4 - rise, 2, 20 + rise, Color{ 34, 74, 100, 255 });
        }
        for (int y = kBedY; y < H; y += 8)
        {
            DrawRectangle(0, y, W, 8, mix(far, near, (float)(y - kBedY) / (float)(H - kBedY)));
        }
        for (int ripple = 0; ripple < 46; ++ripple)
        {
            int y = kBedY + 4 + (int)(hash(ripple, 5) % (std::uint32_t)(H - kBedY - 6));
            int x = (int)(hash(ripple, 6) % (std::uint32_t)W);
            DrawRectangle(x, y, 6 + (int)(hash(ripple, 7) % 12), 1, Fade(BLACK, 0.14f));
        }

        // Light from the surface wobbling over the sand
        for (int line = 0; line < 9; ++line)
        {
            float y = kBedY + 4.0f + line * line * 0.75f;
            for (int x = 0; x < W; x += 3)
            {
                float wobble = std::sin(x * 0.06f + frame.time * 1.1f + line * 2.0f) + std::sin(x * 0.025f - frame.time * 0.8f + line);
                if (wobble > 0.7f)
                {
                    DrawRectangle(x, (int)(y + wobble * 2.0f), 3, 1, Fade(Color{ 220, 250, 230, 255 }, 0.22f));
                }
            }
        }
    }

    // A giant freshwater pearl on a fishing line, lowered for the big parts, throwing spots of light
    void drawPearl(const PartyFrame& frame)
    {
        float down = std::clamp((frame.energy - 0.4f) / 0.5f, 0.0f, 1.0f);
        int y = (int)std::lround(-16.0f + 40.0f * down * down * (3.0f - 2.0f * down));
        const int radius = 12;
        DrawLine(W / 2, kSurfaceY, W / 2, y - radius, Fade(RAYWHITE, 0.6f));
        DrawCircle(W / 2, y, (float)radius + 1.0f, Color{ 92, 84, 128, 255 });
        for (int row = -radius; row < radius; row += 4)
        {
            float middle = (row + 2.0f) / (float)radius;
            float half = radius * std::sqrt(std::max(0.0f, 1.0f - middle * middle));
            for (int column = 0; column < 14; ++column)
            {
                float angle = wrap(column / 14.0f + frame.time * 0.08f, 1.0f) * 2.0f * PI;
                if (std::cos(angle) < 0.0f)
                {
                    continue;
                }
                float left = std::sin(angle) * half;
                float wide = std::max(1.0f, std::cos(angle) * half * 0.42f);
                float bright = hashUnit(column + (int)(frame.time * 5.0f), row + 50);
                Color tile = mix(Color{ 176, 160, 206, 255 }, Color{ 255, 250, 244, 255 }, bright);
                DrawRectangle((int)std::lround(W / 2 + left - wide / 2), y + row, (int)std::ceil(wide), 3, tile);
            }
        }
        if (down > 0.5f && pulse(frame) > 0.4f)
        {
            DrawRectangle(W / 2 - 9, y - 5, 7, 1, RAYWHITE);
            DrawRectangle(W / 2 - 6, y - 8, 1, 7, RAYWHITE);
        }
    }

    void drawSpots(const PartyFrame& frame)
    {
        float strength = std::clamp((frame.energy - 0.4f) / 0.5f, 0.0f, 1.0f) * (0.09f + 0.09f * pulse(frame));
        if (strength <= 0.0f)
        {
            return;
        }
        for (int spot = 0; spot < 26; ++spot)
        {
            float angle = spot * 2.4f + frame.time * 0.35f;
            float reach = 50.0f + 180.0f * hashUnit(spot, 8);
            float x = W / 2 + std::cos(angle) * reach;
            float y = 90.0f + std::sin(angle * 0.7f + spot) * 100.0f;
            DrawEllipse((int)x, (int)y, 7.0f, 4.0f, Fade(lightAt(spot), strength));
        }
    }

    void drawBubbles(const PartyFrame& frame)
    {
        for (int bubble = 0; bubble < 34; ++bubble)
        {
            float speed = 14.0f + 20.0f * hashUnit(bubble, 11);
            float y = H - wrap(frame.time * speed + 300.0f * hashUnit(bubble, 12), (float)(H - kSurfaceY));
            float x = W * hashUnit(bubble, 13) + 4.0f * std::sin(frame.time * 1.5f + bubble);
            float size = 1.0f + 2.0f * hashUnit(bubble, 14);
            DrawCircleLines((int)x, (int)y, size, Fade(Color{ 200, 240, 250, 255 }, 0.55f));
            DrawPixel((int)x - 1, (int)y - 1, Fade(RAYWHITE, 0.8f));
        }
    }

    void drawConfetti(const PartyFrame& frame)
    {
        float amount = std::clamp((frame.energy - 0.7f) / 0.25f, 0.0f, 1.0f);
        for (int piece = 0; piece < (int)(60.0f * amount); ++piece)
        {
            float y = wrap(frame.time * (16.0f + 14.0f * hashUnit(piece, 21)) + 300.0f * hashUnit(piece, 22), (float)H + 10.0f) - 5.0f;
            float x = W * hashUnit(piece, 23) + 8.0f * std::sin(frame.time * 1.8f + piece);
            bool flat = std::sin(frame.time * 6.0f + piece * 2.0f) > 0.0f;
            DrawRectangle((int)x, (int)y, flat ? 3 : 2, flat ? 1 : 2, Fade(lightAt(piece), 0.9f));
        }
    }

    // The outline of a shell, or a smaller copy hung from the hinge at its top
    void drawShell(const Dancer& dancer, float grow, float scale, Color color)
    {
        const int points = 28;
        float w = (dancer.width + grow) * scale;
        float h = (dancer.height + grow) * scale;
        float middle = -4.0f - dancer.height * 2.0f + dancer.height * scale;
        Vector2 fan[points + 2];
        fan[0] = { 0.0f, middle };
        for (int point = 0; point <= points; ++point)
        {
            float angle = -(float)point / points * 2.0f * PI;
            float up = -std::sin(angle);
            fan[point + 1] = { w * std::cos(angle) * (1.0f - dancer.taper * up), middle - h * up };
        }
        DrawTriangleFan(fan, points + 2, color);
    }

    void drawWear(const Dancer& dancer, const PartyFrame& frame, float eyeY, int index)
    {
        float top = -4.0f - dancer.height * 2.0f;
        switch (dancer.wear)
        {
        case Wear::Hat:
            DrawTriangle({ 0.0f, top - 12.0f }, { -6.0f, top + 2.0f }, { 6.0f, top + 2.0f }, lightAt(index));
            DrawLineEx({ -3.0f, top - 4.0f }, { 4.0f, top - 2.0f }, 2.0f, lightAt(index + 2));
            DrawCircleV({ 0.0f, top - 12.0f }, 2.5f, RAYWHITE);
            break;
        case Wear::Shades:
            DrawRectangle(-9, (int)eyeY - 3, 8, 5, Color{ 20, 16, 30, 255 });
            DrawRectangle(1, (int)eyeY - 3, 8, 5, Color{ 20, 16, 30, 255 });
            DrawRectangle(-9, (int)eyeY - 3, 18, 1, Color{ 20, 16, 30, 255 });
            DrawRectangle(-7, (int)eyeY - 2, 2, 1, Color{ 150, 200, 255, 255 });
            DrawRectangle(3, (int)eyeY - 2, 2, 1, Color{ 150, 200, 255, 255 });
            break;
        case Wear::Bow:
            DrawTriangle({ 0.0f, top + 2.0f }, { -8.0f, top - 3.0f }, { -8.0f, top + 7.0f }, lightAt(index));
            DrawTriangle({ 0.0f, top + 2.0f }, { 8.0f, top + 7.0f }, { 8.0f, top - 3.0f }, lightAt(index));
            DrawCircleV({ 0.0f, top + 2.0f }, 2.0f, RAYWHITE);
            break;
        case Wear::Headphones:
            DrawRing({ 0.0f, eyeY }, dancer.width, dancer.width + 2.0f, 180.0f, 360.0f, 20, Color{ 40, 36, 52, 255 });
            DrawRectangle((int)-dancer.width - 2, (int)eyeY - 4, 4, 8, lightAt(index));
            DrawRectangle((int)dancer.width - 2, (int)eyeY - 4, 4, 8, lightAt(index));
            break;
        case Wear::Lure:
        {
            // The lampmussel's own fish-shaped lure, waving on a stalk like a pennant
            float wave = std::sin((float)std::fmod(frame.beat, 4096.0) * PI) * 3.0f;
            float y = top - 9.0f;
            DrawLineEx({ 0.0f, top + 2.0f }, { 2.0f + wave * 0.5f, y }, 2.0f, kFlesh);
            Color fish = wrap((float)std::fmod(frame.beat, 4096.0), 2.0f) < 1.0f ? Color{ 255, 170, 80, 255 } : Color{ 255, 220, 120, 255 };
            float x = 4.0f + wave * 0.5f;
            DrawEllipse((int)x, (int)y, 7.0f, 4.0f, fish);
            DrawTriangle({ x - 6.0f, y }, { x - 11.0f, y - 4.0f + wave }, { x - 11.0f, y + 4.0f + wave }, fish);
            DrawRectangle((int)x + 3, (int)y - 2, 2, 2, BLACK);
            break;
        }
        case Wear::None:
            break;
        }
    }

    void drawFace(const PartyFrame& frame, const DancePose& pose, float eyeY, int index)
    {
        bool blinking = wrap(frame.time + index * 0.73f, 3.1f) < 0.12f;
        for (int side : { -1, 1 })
        {
            float x = side * 5.0f;
            if (blinking || pose.mouth > 0.75f)
            {
                DrawRectangle((int)x - 2, (int)eyeY, 5, 1, BLACK); // Blinking, or beaming
                DrawRectangle((int)x - 1, (int)eyeY - 1, 3, 1, BLACK);
            }
            else
            {
                DrawCircleV({ x, eyeY }, 3.2f, RAYWHITE);
                DrawRectangle((int)x - 1, (int)eyeY - 1, 2, 3, BLACK);
            }
            DrawRectangle((int)(side * 8.0f) - 1, (int)eyeY + 4, 3, 2, Color{ 240, 120, 120, 200 });
        }
        // A smile, opening wide on the beat
        int smileY = (int)eyeY + 5;
        int open = 1 + (int)std::lround(4.0f * pose.mouth);
        Color lips{ 92, 28, 44, 255 };
        DrawRectangle(-4, smileY - 1, 1, 2, lips);
        DrawRectangle(4, smileY - 1, 1, 2, lips);
        for (int row = 0; row <= open; ++row)
        {
            int half = 3 - row * 2 / (open + 1);
            DrawRectangle(-half, smileY + row, half * 2 + 1, 1, open > 2 && row == open - 1 ? Color{ 240, 130, 130, 255 } : lips);
        }
    }

    // The researcher, in a snorkel mask, dancing at the left edge clear of the credits, arms up on the big parts
    void drawResearcherGuest(const PartyFrame& frame)
    {
        DancePose dance = danceAt(frame.beat, 0, frame.energy);
        const float x = 34.0f;
        const float scale = 0.55f;
        DrawEllipse((int)x, 172, 30, 5, Fade(BLACK, 0.3f));

        rlPushMatrix();
        rlTranslatef(std::round(x + dance.x * 0.3f), std::round(126.0f - dance.lift * 0.3f), 0.0f);
        rlScalef(scale, scale, 1.0f);
        rlTranslatef(-x, (float)-LakeBackdrop::SHORE_Y, 0.0f);
        drawResearcherLegs(x, std::sin((float)std::fmod(frame.beat, 4096.0) * PI) * frame.energy);

        ResearcherPose pose;
        pose.x = x;
        pose.lean = std::clamp(dance.lean / 12.0f, -1.0f, 1.0f);
        pose.look = std::clamp(0.6f + dance.lean / 15.0f, -1.0f, 1.0f); // Watching the dancers
        pose.face = dance.mouth > 0.6f ? ResearcherFace::Delighted : ResearcherFace::Smile;
        pose.snorkelling = true;
        ResearcherShoulders shoulders = drawResearcher(pose, x, (int)(frame.time * 60.0f));
        for (int side : { -1, 1 })
        {
            float raised = side < 0 ? dance.leftArm : dance.rightArm;
            Vector2 from = side < 0 ? shoulders.left : shoulders.right;
            Vector2 down{ from.x + side * 14.0f, from.y + 52.0f };
            Vector2 up{ from.x + side * 22.0f, from.y - 50.0f };
            Vector2 wrist{ down.x + (up.x - down.x) * raised, down.y + (up.y - down.y) * raised };
            drawResearcherArm(from, wrist);
            drawResearcherHand(wrist);
        }
        rlPopMatrix();

        // Bubbles from the top of his snorkel
        for (int bubble = 0; bubble < 4; ++bubble)
        {
            float rise = wrap(frame.time * 18.0f + bubble * 9.0f, 36.0f);
            DrawCircleLines((int)(x + 18.0f + 2.0f * std::sin(frame.time * 3.0f + bubble)), (int)(50.0f - rise), 1.0f + bubble % 2, Fade(Color{ 200, 240, 250, 255 }, 0.7f * (1.0f - rise / 36.0f)));
        }
    }

    // Ruggles galloping back and forth in front of everyone, leaping on the beat when the music is big
    void drawRugglesGuest(const PartyFrame& frame)
    {
        const float speed = 60.0f;
        const float lap = (float)W + 100.0f;
        float along = wrap(frame.time * speed, lap * 2.0f);
        int facing = along < lap ? 1 : -1;
        float x = facing > 0 ? along - 50.0f : (float)W + 50.0f - (along - lap);
        float hop = wrap((float)std::fmod(frame.beat, 4096.0), 2.0f) / 2.0f;
        bool leaping = frame.energy > 0.7f;
        float lift = leaping ? 22.0f * std::sin(hop * PI) : 0.0f;
        float y = 213.0f;
        DrawEllipse((int)x, (int)y, 16.0f - lift * 0.3f, 3.0f, Fade(BLACK, 0.35f));
        rlPushMatrix();
        rlTranslatef(std::round(x), std::round(y - lift), 0.0f);
        rlScalef(0.8f, 0.8f, 1.0f);
        drawRuggles(Vector2{ 0.0f, 0.0f }, facing, leaping && lift > 4.0f ? RugglesMove::Leap : RugglesMove::Run, (int)(frame.time * 60.0f), false);
        rlPopMatrix();
    }

    void drawDancer(const Dancer& dancer, int index, const PartyFrame& frame)
    {
        int fromLeft = (int)std::lround((dancer.x - kDancers[4].x) / 37.5f);
        DancePose pose = danceAt(frame.beat, fromLeft, frame.energy);
        float size = dancer.size;

        // A pool of light, and a shadow that shrinks as they jump
        float glow = 0.14f + 0.5f * pulse(frame);
        int color = index + (int)std::fmod(std::floor(frame.beat), 1000.0);
        DrawEllipse((int)dancer.x, (int)dancer.y, 25.0f * size, 7.0f * size, Fade(lightAt(color), glow));
        DrawEllipse((int)std::lround(dancer.x + pose.x), (int)dancer.y, (14.0f - pose.lift * 0.2f) * size, 3.0f, Fade(BLACK, 0.35f));

        rlPushMatrix();
        rlTranslatef(std::round(dancer.x + pose.x), std::round(dancer.y - pose.lift), 0.0f);
        rlRotatef(pose.lean, 0.0f, 0.0f, 1.0f);
        float turned = std::max(0.16f, std::fabs(pose.turn));
        rlScalef(size * turned * (2.0f - pose.stretch), size * pose.stretch, 1.0f);

        float middle = -4.0f - dancer.height;
        float eyeY = std::round(middle - 1.0f);
        for (int side : { -1, 1 })
        {
            float raised = side < 0 ? pose.leftArm : pose.rightArm;
            float angle = (55.0f - 125.0f * raised) * DEG2RAD;
            Vector2 shoulder{ side * (dancer.width - 2.0f), middle + 4.0f };
            Vector2 hand{ shoulder.x + side * std::cos(angle) * 12.0f, shoulder.y + std::sin(angle) * 12.0f };
            DrawLineEx(shoulder, hand, 3.5f, kFlesh);
            DrawCircleV(hand, 2.5f, kFlesh);
        }
        DrawEllipse(-5, -2, 5.0f, 3.0f, shade(kFlesh, 0.85f));
        DrawEllipse(5, -2, 5.0f, 3.0f, kFlesh);

        Color outline = shade(dancer.shell, 0.4f);
        drawShell(dancer, 1.2f, 1.0f, outline);
        drawShell(dancer, 0.0f, 1.0f, dancer.shell);
        drawShell(dancer, 0.0f, 0.84f, dancer.rays ? shade(dancer.shell, 0.94f) : dancer.band);
        drawShell(dancer, 0.0f, 0.74f, dancer.shell);
        drawShell(dancer, 0.0f, 0.54f, dancer.rays ? shade(dancer.shell, 0.94f) : dancer.band);
        drawShell(dancer, 0.0f, 0.46f, dancer.shell);
        if (dancer.rays)
        {
            for (int ray = -2; ray <= 2; ++ray)
            {
                Vector2 hinge{ ray * 0.8f, middle - dancer.height + 3.0f };
                Vector2 end{ ray * dancer.width * 0.38f, middle + dancer.height * (0.88f - 0.1f * std::abs((float)ray)) };
                DrawLineEx(hinge, end, 1.5f, dancer.band);
            }
        }
        if (pose.turn > -0.1f)
        {
            drawFace(frame, pose, eyeY, index);
        }
        if (pose.turn > -0.1f || dancer.wear != Wear::Shades)
        {
            drawWear(dancer, frame, eyeY, index);
        }
        rlPopMatrix();
    }
}

void drawParty(const PartyFrame& frame)
{
    float sunk = std::clamp(frame.sunk, 0.0f, 1.0f);
    Camera2D camera{};
    camera.offset.y = std::round((1.0f - sunk * sunk * (3.0f - 2.0f * sunk)) * kSinkDistance);
    camera.zoom = 1.0f;
    BeginMode2D(camera);
    drawWater(frame);
    drawChamp(frame);
    drawPerch(frame);
    drawWeeds(frame, false);
    drawBed(frame);
    drawSpots(frame);
    drawResearcherGuest(frame);
    for (int index = 0; index < (int)std::size(kDancers); ++index)
    {
        drawDancer(kDancers[index], index, frame);
    }
    drawRugglesGuest(frame);
    drawWeeds(frame, true);
    drawPearl(frame);
    drawBubbles(frame);
    drawConfetti(frame);
    EndMode2D();
}
