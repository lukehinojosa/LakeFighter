#include "ResearcherView.h"

#include <algorithm>
#include <cmath>

#include <rlgl.h>

#include "LakeBackdrop.h"

namespace
{
    const Color kOutline{ 30, 22, 34, 255 };
    const Color kSkin{ 224, 152, 118, 255 };
    const Color kSkinShade{ 192, 114, 90, 255 };
    const Color kBlush{ 236, 116, 108, 110 };
    const Color kCap{ 36, 36, 44, 255 };
    const Color kCapLight{ 62, 62, 74, 255 };
    const Color kPatch{ 240, 140, 40, 255 };
    const Color kHair{ 176, 172, 166, 255 };
    const Color kHairDark{ 124, 120, 116, 255 };
    const Color kBeard{ 212, 208, 202, 255 };
    const Color kBeardShade{ 160, 156, 150, 255 };
    const Color kBrimUnder{ 22, 22, 28, 255 };
    const Color kShirt{ 44, 62, 98, 255 };
    const Color kShirtDark{ 30, 42, 70, 255 };
    const Color kShirtLight{ 64, 86, 128, 255 };
    const Color kIris{ 84, 146, 200, 255 };
    const Color kMouth{ 96, 32, 36, 255 };
    const Color kTeeth{ 250, 248, 240, 255 };
    const Color kTongue{ 230, 110, 120, 255 };
    const Color kWater{ 70, 100, 140, 150 };
    const Color kRipple{ 200, 220, 240, 200 };

    // An ellipse drawn row by row, so its edge lands on whole pixels; only rows from top to bottom are filled
    void fillEllipse(int cx, int cy, int rx, int ry, Color color, int top = -10000, int bottom = 10000)
    {
        for (int y = std::max(cy - ry, top); y <= std::min(cy + ry, bottom); ++y)
        {
            float t = (float)(y - cy) / (float)ry;
            int half = (int)std::round((float)rx * std::sqrt(std::max(0.0f, 1.0f - t * t)));
            DrawRectangle(cx - half, y, half * 2 + 1, 1, color);
        }
    }

    void outlinedEllipse(int cx, int cy, int rx, int ry, Color color)
    {
        fillEllipse(cx, cy, rx + 1, ry + 1, kOutline);
        fillEllipse(cx, cy, rx, ry, color);
    }

    void drawTorso(int cx, int top, int lean, bool inLake)
    {
        const int bottom = LakeBackdrop::SHORE_Y;
        int shoulderY = top + 10;
        int left = cx - 52 + lean;
        int right = cx + 52 + lean;

        // Rounded shoulders over a body that narrows a little toward the waist
        outlinedEllipse(left + 12, shoulderY + 4, 13, 12, kShirt);
        outlinedEllipse(right - 12, shoulderY + 4, 13, 12, kShirt);
        DrawRectangle(left + 6, top - 1, right - left - 12, 2, kOutline);
        DrawRectangle(left + 6, top + 1, right - left - 12, 16, kShirt);
        for (int y = shoulderY + 4; y < bottom; ++y)
        {
            int inset = (y - shoulderY) / 9;
            int lx = left + inset;
            int rx = right - inset;
            DrawRectangle(lx - 1, y, 1, 1, kOutline);
            DrawRectangle(rx, y, 1, 1, kOutline);
            DrawRectangle(lx, y, rx - lx, 1, kShirt);
            DrawRectangle(lx, y, 6, 1, kShirtDark); // Shade down each side
            DrawRectangle(rx - 6, y, 6, 1, kShirtDark);
        }
        DrawRectangle(left + 14, shoulderY - 6, right - left - 28, 2, kShirtLight); // Light catching the chest

        // Submerged from the waist: the lake over him, with ripples where it meets him
        if (inLake)
        {
            DrawRectangle(left - 2, bottom - 12, right - left + 4, 12, kWater);
            DrawRectangle(left - 6, bottom - 12, right - left + 12, 1, kRipple);
        }
    }

    void drawEyes(int hx, int ey, float look, ResearcherFace face, bool blink)
    {
        int lookX = (int)std::round(look * 1.5f);
        for (int side = -1; side <= 1; side += 2)
        {
            int ex = hx + side * 10;
            if (face == ResearcherFace::Delighted)
            {
                // Happy closed arcs
                DrawRectangle(ex - 3, ey, 1, 2, kOutline);
                DrawRectangle(ex - 2, ey - 1, 5, 1, kOutline);
                DrawRectangle(ex + 3, ey, 1, 2, kOutline);
            }
            else if (face == ResearcherFace::Ouch)
            {
                // Squeezed shut, pointing in
                DrawRectangle(ex - 3 * side, ey - 2, 2, 1, kOutline);
                DrawRectangle(ex - side, ey - 1, 2, 1, kOutline);
                DrawRectangle(ex + side, ey, 2, 1, kOutline);
                DrawRectangle(ex - side, ey + 1, 2, 1, kOutline);
                DrawRectangle(ex - 3 * side, ey + 2, 2, 1, kOutline);
            }
            else if (face == ResearcherFace::Dizzy)
            {
                // Crosses for eyes
                for (int step = -2; step <= 2; ++step)
                {
                    DrawRectangle(ex + step, ey + step, 1, 1, kOutline);
                    DrawRectangle(ex + step, ey - step, 1, 1, kOutline);
                }
            }
            else if (blink)
            {
                DrawRectangle(ex - 3, ey, 7, 1, kOutline);
            }
            else
            {
                DrawRectangle(ex - 4, ey - 2, 9, 6, kOutline);
                DrawRectangle(ex - 3, ey - 1, 7, 4, RAYWHITE);
                DrawRectangle(ex - 1 + lookX, ey - 1, 3, 4, kIris);
                DrawRectangle(ex + lookX, ey, 1, 2, kOutline);
                DrawRectangle(ex - 1 + lookX, ey - 1, 1, 1, RAYWHITE); // A glint
            }

            // Bushy grey brows, angled by mood
            int inner = 0;
            if (face == ResearcherFace::Focused)
            {
                inner = 2;
            }
            else if (face == ResearcherFace::Ouch || face == ResearcherFace::Delighted)
            {
                inner = -2;
            }
            int browY = ey - 5;
            for (int x = 0; x < 9; ++x)
            {
                int bx = ex - 4 + x;
                int towardMiddle = side < 0 ? x : 8 - x;
                int lift = inner * towardMiddle / 8;
                DrawRectangle(bx, browY + lift, 1, 2, kHairDark);
                DrawRectangle(bx, browY + lift, 1, 1, kHair);
            }
        }
    }

    void drawMouth(int hx, int my, ResearcherFace face, int uiTick)
    {
        switch (face)
        {
        case ResearcherFace::Delighted:
            DrawRectangle(hx - 10, my - 2, 21, 9, kOutline);
            DrawRectangle(hx - 9, my - 1, 19, 7, kMouth);
            DrawRectangle(hx - 9, my - 1, 19, 3, kTeeth);
            DrawRectangle(hx - 5, my + 4, 11, 2, kTongue);
            DrawRectangle(hx - 12, my - 3, 3, 1, kOutline); // Corners turned right up
            DrawRectangle(hx + 10, my - 3, 3, 1, kOutline);
            break;
        case ResearcherFace::Focused:
            DrawRectangle(hx - 7, my + 1, 14, 2, kOutline);
            DrawRectangle(hx + 3, my + 3, 4, 3, kTongue); // Tongue poking out in concentration
            DrawRectangle(hx + 3, my + 5, 4, 1, kSkinShade);
            break;
        case ResearcherFace::Ouch:
            DrawRectangle(hx - 4, my - 1, 9, 8, kOutline);
            DrawRectangle(hx - 3, my, 7, 6, kMouth);
            break;
        case ResearcherFace::Dizzy:
            for (int x = -8; x <= 8; ++x)
            {
                int wobble = ((x + 8 + uiTick / 6) / 3) % 2;
                DrawRectangle(hx + x, my + 1 + wobble, 1, 2, kOutline);
            }
            break;
        case ResearcherFace::Smile:
            DrawRectangle(hx - 9, my - 1, 19, 6, kOutline);
            DrawRectangle(hx - 8, my, 17, 4, kMouth);
            DrawRectangle(hx - 8, my, 17, 2, kTeeth);
            DrawRectangle(hx - 11, my - 2, 3, 1, kOutline);
            DrawRectangle(hx + 9, my - 2, 3, 1, kOutline);
            break;
        }
    }

    // A small hash for speckling the stubble the same way every frame
    bool speckle(int x, int y, int every)
    {
        unsigned int h = (unsigned int)(x * 374761393 + y * 668265263);
        h = (h ^ (h >> 13)) * 1274126177u;
        return (h >> 16) % (unsigned int)every == 0;
    }

    // A dive mask over his eyes, its strap round the back of his head, and a yellow snorkel up the side
    void drawMask(int fx, int eyeY, int hx, int hy, int rx)
    {
        const Color frame{ 40, 44, 56, 255 };
        const Color glass{ 170, 220, 240, 90 };
        const Color snorkel{ 250, 200, 50, 255 };
        DrawRectangle(hx - rx - 1, eyeY - 2, rx * 2 + 3, 4, frame);
        DrawRectangle(fx - 19, eyeY - 8, 39, 16, frame);
        DrawRectangle(fx - 17, eyeY - 6, 16, 12, glass);
        DrawRectangle(fx + 2, eyeY - 6, 16, 12, glass);
        DrawRectangle(fx - 15, eyeY - 5, 4, 1, Fade(RAYWHITE, 0.8f)); // Glints on the glass
        DrawRectangle(fx + 4, eyeY - 5, 4, 1, Fade(RAYWHITE, 0.8f));
        DrawRectangle(fx - 3, eyeY + 4, 7, 5, frame); // Over his nose

        int tubeX = hx + rx + 4;
        DrawRectangle(tubeX - 1, hy - 34, 6, 46, kOutline);
        DrawRectangle(tubeX, hy - 33, 4, 44, snorkel);
        DrawRectangle(tubeX - 2, hy - 36, 8, 4, kOutline);
        DrawRectangle(tubeX - 1, hy - 35, 6, 2, Color{ 255, 120, 60, 255 });
        DrawRectangle(fx + 6, hy + 10, tubeX - fx - 2, 5, kOutline); // Across to his mouth
        DrawRectangle(fx + 7, hy + 11, tubeX - fx - 3, 3, snorkel);
    }

    // turn slides the face toward one side within the head, so he looks left or right
    void drawHead(int hx, int hy, const ResearcherPose& pose, int uiTick, int turn)
    {
        int fx = hx + turn;
        const int rx = 23;
        const int ry = 26;

        // Neck, then ears, then the face over them
        DrawRectangle(hx - 15, hy + 16, 30, 18, kOutline);
        DrawRectangle(hx - 14, hy + 16, 28, 18, kSkinShade);
        for (int side = -1; side <= 1; side += 2)
        {
            int earX = hx + side * (rx + 1) - turn / 2;
            outlinedEllipse(earX, hy + 1, 4, 7, kSkin);
            DrawRectangle(earX - 1, hy - 1, 2, 4, kSkinShade);
        }
        outlinedEllipse(hx, hy, rx, ry, kSkin);

        // Short grey hair showing under the cap at the sides
        for (int side = -1; side <= 1; side += 2)
        {
            int x = side < 0 ? hx - rx : hx + rx - 5;
            DrawRectangle(x, hy - 16, 6, 13, kHair);
            DrawRectangle(x + (side < 0 ? 0 : 4), hy - 16, 2, 13, kHairDark);
        }

        // Salt and pepper stubble over the jaw and chin, rising toward the ears, with skin showing through
        for (int y = hy; y <= hy + ry; ++y)
        {
            for (int x = hx - rx; x <= hx + rx; ++x)
            {
                float dx = (float)(x - hx) / rx;
                float dy = (float)(y - hy) / ry;
                float edge = 0.32f - 0.22f * dx * dx; // Where the stubble starts down the face
                if (dx * dx + dy * dy > 0.94f || dy < edge)
                {
                    continue;
                }
                Color color = kBeard;
                if (speckle(x, y, 3))
                {
                    color = kBeardShade;
                }
                else if (speckle(x + 11, y, 7))
                {
                    color = kSkin;
                }
                DrawRectangle(x, y, 1, 1, color);
            }
        }
        int beardTop = hy + 8;
        fillEllipse(fx, beardTop + 3, 9, 2, kBeard); // The moustache
        DrawRectangle(fx - 8, beardTop + 5, 17, 1, kBeardShade);

        for (int side = -1; side <= 1; side += 2)
        {
            fillEllipse(fx + side * 14, hy + 2, 4, 2, kBlush);
        }

        // Nose
        DrawRectangle(fx - 3, hy - 3, 6, 9, kSkinShade);
        DrawRectangle(fx - 2, hy - 3, 3, 7, kSkin);
        DrawRectangle(fx - 4, hy + 5, 8, 2, kSkinShade);

        drawMouth(fx, beardTop + 9, pose.face, uiTick);

        // A baseball cap seen from the front: a low dome in panels, the patch, then the curved brim over his brow
        int capBottom = hy - 18;
        int crownTop = hy - ry - 7;
        int crownRy = capBottom - crownTop;
        fillEllipse(hx, capBottom, rx + 2, crownRy + 1, kOutline, crownTop - 1, capBottom);
        fillEllipse(hx, capBottom, rx + 1, crownRy, kCap, crownTop, capBottom);
        fillEllipse(hx - 6, capBottom, 9, crownRy - 3, kCapLight, crownTop + 3, capBottom);
        for (int side = -1; side <= 1; side += 2)
        {
            for (int y = crownTop + 2; y < capBottom; ++y)
            {
                int x = fx + side * (6 + (y - crownTop) / 2); // Seams between the panels
                DrawRectangle(x, y, 1, 1, kOutline);
            }
        }
        DrawRectangle(fx - 5, capBottom - 9, 11, 6, kOutline);
        DrawRectangle(fx - 4, capBottom - 8, 9, 4, kPatch);
        DrawRectangle(fx - 2, capBottom - 7, 5, 2, Color{ 255, 210, 120, 255 });
        DrawRectangle(hx, crownTop - 1, 1, 2, kCapLight); // The button on top
        int brimRx = rx + 6;
        for (int x = -brimRx; x <= brimRx; ++x)
        {
            float t = (float)x / (float)brimRx;
            int top = capBottom - 1 + (int)std::round(3.0f * t * t);
            int bottom = capBottom + 6 - (int)std::round(2.0f * t * t * t * t); // The brim curves down in the middle
            DrawRectangle(hx + x, top - 1, 1, bottom - top + 2, kOutline);
            DrawRectangle(hx + x, top, 1, std::max(1, bottom - top - 2), kCap);
            DrawRectangle(hx + x, bottom - 2, 1, 2, kBrimUnder);
        }
        DrawRectangle(hx - rx + 2, capBottom, (rx - 2) * 2 + 1, 1, kCapLight);
        DrawRectangle(hx - rx + 6, capBottom + 7, (rx - 6) * 2 + 1, 1, Fade(kSkinShade, 0.9f)); // Shadow on his brow

        // Eyes and brows last, so the brows peek out just under the brim
        bool blink = (uiTick % 230) < 7;
        int eyeY = hy - 6;
        drawEyes(fx, eyeY, pose.look, pose.face, blink);

        if (pose.snorkelling)
        {
            drawMask(fx, eyeY, hx, hy, rx);
            return;
        }

        // Smile lines at the corners of his eyes
        if (pose.face == ResearcherFace::Smile || pose.face == ResearcherFace::Delighted)
        {
            for (int side = -1; side <= 1; side += 2)
            {
                int x = fx + side * 17;
                DrawRectangle(x, eyeY - 1, side, 1, kSkinShade);
                DrawRectangle(x + side, eyeY + 1, side, 1, kSkinShade);
                DrawRectangle(x, eyeY + 3, side, 1, kSkinShade);
            }
        }
    }
}

namespace
{
    // The back of his head, wading away: short grey hair, ears, and the cap's strap at the back
    void drawHeadBack(int hx, int hy)
    {
        const int rx = 23;
        const int ry = 26;
        DrawRectangle(hx - 15, hy + 16, 30, 18, kOutline);
        DrawRectangle(hx - 14, hy + 16, 28, 18, kSkinShade);
        for (int side = -1; side <= 1; side += 2)
        {
            outlinedEllipse(hx + side * (rx + 1), hy + 1, 4, 7, kSkin);
        }
        outlinedEllipse(hx, hy, rx, ry, kHair);
        for (int y = hy - ry; y <= hy + ry; ++y)
        {
            for (int x = hx - rx; x <= hx + rx; ++x)
            {
                float dx = (float)(x - hx) / rx;
                float dy = (float)(y - hy) / ry;
                if (dx * dx + dy * dy <= 0.9f && speckle(x, y, 4))
                {
                    DrawRectangle(x, y, 1, 1, kHairDark);
                }
            }
        }
        fillEllipse(hx, hy + ry - 2, 12, 5, kSkinShade, hy + ry - 6, hy + ry); // The back of his neck under the hair

        int capBottom = hy - 14;
        int crownTop = hy - ry - 7;
        int crownRy = capBottom - crownTop;
        fillEllipse(hx, capBottom, rx + 2, crownRy + 1, kOutline, crownTop - 1, capBottom + 1);
        fillEllipse(hx, capBottom, rx + 1, crownRy, kCap, crownTop, capBottom);
        fillEllipse(hx + 6, capBottom, 9, crownRy - 3, kCapLight, crownTop + 3, capBottom);
        DrawRectangle(hx, crownTop - 1, 1, 2, kCapLight); // The button on top

        // The gap above the strap, with hair showing through
        fillEllipse(hx, capBottom, 7, 6, kOutline, capBottom - 6, capBottom);
        fillEllipse(hx, capBottom, 6, 5, kHair, capBottom - 5, capBottom);
        DrawRectangle(hx - 8, capBottom - 1, 17, 3, kOutline);
        DrawRectangle(hx - 7, capBottom, 15, 1, kCapLight);
    }
}

ResearcherShoulders drawResearcher(const ResearcherPose& pose, float screenX, int uiTick)
{
    int cx = (int)std::round(screenX);
    int lean = (int)std::round(pose.lean * 3.0f);
    int breathe = (int)std::round(std::sin((float)uiTick * 0.05f));
    if (pose.distance > 0.0f)
    {
        breathe = (int)std::round(std::sin((float)uiTick * 0.18f) * 2.0f); // Each stride through the water
    }
    int torsoTop = 90 + breathe;

    // Far out on the lake he is drawn smaller and higher, standing on a line toward the horizon
    float scale = 1.0f / (1.0f + 3.0f * pose.distance);
    float waistY = (float)LakeBackdrop::HORIZON_Y + 4.0f + (float)(LakeBackdrop::SHORE_Y - LakeBackdrop::HORIZON_Y - 4) * scale;
    rlPushMatrix();
    rlTranslatef((float)cx, waistY, 0.0f);
    rlScalef(scale, scale, 1.0f);
    rlTranslatef((float)-cx, (float)-LakeBackdrop::SHORE_Y, 0.0f);

    drawTorso(cx, torsoTop, lean, !pose.snorkelling);

    Vector2 left{ (float)(cx - 44 + lean), (float)(torsoTop + 10) };
    Vector2 right{ (float)(cx + 44 + lean), (float)(torsoTop + 10) };
    if (pose.leftArmResting)
    {
        drawResearcherArm(left, Vector2{ left.x - 10.0f, (float)LakeBackdrop::SHORE_Y - 2.0f });
    }
    if (pose.rightArmResting)
    {
        drawResearcherArm(right, Vector2{ right.x + 10.0f, (float)LakeBackdrop::SHORE_Y - 2.0f });
    }

    // Dizzy, his head wobbles side to side; watching Ruggles, it turns to follow him
    int wobble = pose.face == ResearcherFace::Dizzy ? (int)std::round(std::sin((float)uiTick * 0.15f) * 3.0f) : 0;
    float shift = pose.watchingRuggles ? 4.0f : 2.0f;
    int hx = cx + lean * 2 + (int)std::round(pose.look * shift) + wobble;
    int turn = (int)std::round(pose.look * (pose.watchingRuggles ? 5.0f : 1.0f));
    int hy = 56 + breathe + (pose.face == ResearcherFace::Ouch ? 2 : 0);
    ResearcherPose face = pose;
    if (pose.watchingRuggles)
    {
        face.look = pose.look < 0.0f ? -1.5f : 1.5f; // Eyes right over to the side he is looking
    }
    if (pose.facingAway)
    {
        drawHeadBack(cx + lean * 2, hy);
        DrawRectangle(cx + lean * 2 - 14, torsoTop - 2, 28, 3, kOutline);
        DrawRectangle(cx + lean * 2 - 12, torsoTop - 1, 24, 2, kShirt);
    }
    else
    {
        drawHead(hx, hy, face, uiTick, turn);

        // Collar of the tee around the neck
        DrawRectangle(hx - 14, torsoTop - 2, 28, 3, kOutline);
        DrawRectangle(hx - 12, torsoTop - 1, 24, 2, kShirtLight);
    }
    rlPopMatrix();

    auto place = [&](Vector2 point) {
        return Vector2{ (float)cx + (point.x - (float)cx) * scale, waistY + (point.y - (float)LakeBackdrop::SHORE_Y) * scale };
    };
    ResearcherShoulders shoulders;
    shoulders.left = place(left);
    shoulders.right = place(right);
    return shoulders;
}

void drawResearcherHand(Vector2 wrist)
{
    DrawCircleV(wrist, 9.0f, kOutline);
    DrawCircleV(wrist, 7.5f, kSkin);
    DrawCircleV(Vector2{ wrist.x - 2.0f, wrist.y - 2.0f }, 3.0f, Fade(RAYWHITE, 0.2f));
}

void drawResearcherLegs(float screenX, float step)
{
    const Color khaki{ 180, 154, 104, 255 };
    const Color khakiDark{ 146, 122, 80, 255 };
    const Color shoe{ 70, 74, 82, 255 };
    int cx = (int)std::round(screenX);
    const int waist = LakeBackdrop::SHORE_Y;
    for (int side = -1; side <= 1; side += 2)
    {
        int lift = (int)std::round(std::max(0.0f, step * (float)side) * 8.0f);
        int x = cx + side * 22 - 9;
        int foot = waist + 74 - lift;
        DrawRectangle(x - 1, waist + 28, 20, foot - waist - 28, kOutline);
        DrawRectangle(x, waist + 28, 18, foot - waist - 28, kSkin);
        DrawRectangle(x + (side < 0 ? 0 : 12), waist + 28, 6, foot - waist - 28, kSkinShade);
        DrawRectangle(x - 4 + side * 3, foot - 1, 27, 11, kOutline);
        DrawRectangle(x - 3 + side * 3, foot, 25, 9, shoe);
        DrawRectangle(x - 3 + side * 3, foot + 6, 25, 3, RAYWHITE); // Sneaker soles
    }
    DrawRectangle(cx - 47, waist - 3, 95, 36, kOutline);
    DrawRectangle(cx - 46, waist - 2, 93, 34, khaki);
    DrawRectangle(cx - 1, waist + 12, 2, 20, kOutline); // Between the legs
    DrawRectangle(cx - 46, waist - 2, 93, 4, khakiDark); // Belt line
    DrawRectangle(cx - 30, waist + 6, 12, 1, khakiDark); // Pockets
    DrawRectangle(cx + 18, waist + 6, 12, 1, khakiDark);
}

void drawResearcherArm(Vector2 shoulder, Vector2 wrist)
{
    DrawLineEx(shoulder, wrist, 15.0f, kOutline);
    DrawLineEx(shoulder, wrist, 12.0f, kSkin);
    float length = std::max(1.0f, std::hypot(wrist.x - shoulder.x, wrist.y - shoulder.y));
    Vector2 along{ (wrist.x - shoulder.x) / length, (wrist.y - shoulder.y) / length };
    Vector2 shade{ shoulder.x + along.y * 3.0f, shoulder.y - along.x * 3.0f };
    Vector2 shadeEnd{ wrist.x + along.y * 3.0f, wrist.y - along.x * 3.0f };
    DrawLineEx(shade, shadeEnd, 3.0f, kSkinShade);

    // The short sleeve over the top of the arm
    float sleeve = std::min(22.0f, length);
    Vector2 sleeveEnd{ shoulder.x + along.x * sleeve, shoulder.y + along.y * sleeve };
    DrawLineEx(shoulder, sleeveEnd, 21.0f, kOutline);
    DrawLineEx(shoulder, sleeveEnd, 18.0f, kShirt);
    DrawCircleV(shoulder, 10.0f, kShirt);
}

namespace
{
    const Color kFur{ 60, 42, 34, 255 };
    const Color kFurDark{ 40, 28, 24, 255 };
    const Color kFurLight{ 104, 74, 52, 255 };
    const Color kFurTip{ 172, 150, 128, 255 };
    const Color kHarness{ 130, 180, 230, 255 };
    const Color kHarnessDark{ 84, 130, 184, 255 };
    const Color kRing{ 220, 224, 230, 255 };

    // Rectangles placed as if Ruggles faces right, flipped when he faces left
    struct DogPainter
    {
        int x;
        int y;
        int facing;
        bool flash;

        void rect(int left, int top, int width, int height, Color color) const
        {
            int screenX = facing > 0 ? x + left : x - left - width;
            DrawRectangle(screenX, y + top, width, height, flash ? RAYWHITE : color);
        }

        void outlined(int left, int top, int width, int height, Color color) const
        {
            rect(left - 1, top - 1, width + 2, height + 2, kOutline);
            rect(left, top, width, height, color);
        }

        // A leg from the hip down, swung forward or back by reach
        void leg(int hipX, int hipY, int length, int reach, Color color) const
        {
            int steps = std::max(1, length);
            for (int step = 0; step <= steps; ++step)
            {
                int along = hipX + reach * step / steps;
                rect(along - 3, hipY + step, 6, 1, kOutline);
                rect(along - 2, hipY + step, 4, 1, color);
            }
            rect(hipX + reach - 3, hipY + length, 7, 2, kOutline); // Paw
        }
    };
}

void drawRuggles(Vector2 bottom, int facing, RugglesMove move, int frames, bool flash)
{
    DogPainter dog{ (int)std::round(bottom.x), (int)std::round(bottom.y), facing < 0 ? -1 : 1, flash };
    int cycle = (frames / 3) % 4;
    int bob = move == RugglesMove::Run ? (cycle % 2 == 0 ? -1 : 0) : 0;
    int lower = move == RugglesMove::Dig ? 4 : 0; // Head and chest down at the sand

    // Legs behind the body first: the far pair darker
    if (move == RugglesMove::Leap)
    {
        dog.leg(14, -16, 12, 10, kFurDark);
        dog.leg(-14, -16, 12, -10, kFurDark);
    }
    else if (move == RugglesMove::Dig)
    {
        int scrape = (frames / 2) % 2 == 0 ? 4 : -2;
        dog.leg(12, -14 + lower, 10, scrape, kFurDark);
        dog.leg(-14, -16, 14, -2, kFurDark);
    }
    else
    {
        const int swing[4] = { 8, 3, -6, -2 };
        dog.leg(13, -16 + bob, 14, swing[cycle], kFurDark);
        dog.leg(-14, -16 + bob, 14, -swing[(cycle + 2) % 4], kFurDark);
    }

    // The bushy tail, up and wagging while he digs
    int wag = move == RugglesMove::Dig ? ((frames / 4) % 2 == 0 ? -3 : 1) : 0;
    int tailY = (move == RugglesMove::Dig ? -34 : -28) + bob + wag;
    dog.outlined(-36, tailY, 17, 10, kFur);
    dog.outlined(-40, tailY + 3, 6, 6, kFurTip); // The pale end of his plume
    dog.rect(-32, tailY + 1, 8, 2, kFurLight);
    dog.rect(-34, tailY + 10, 3, 2, kFur);
    dog.rect(-28, tailY + 10, 3, 3, kFur);

    // Shaggy body, with fur hanging ragged underneath
    int bodyTop = -32 + bob + lower / 2;
    dog.outlined(-23, bodyTop, 41, 18, kFur);
    for (int tuft = 0; tuft < 7; ++tuft)
    {
        dog.rect(-21 + tuft * 6, bodyTop - 2, 4, 2, kOutline); // Shaggy coat along his back
        dog.rect(-20 + tuft * 6, bodyTop - 1, 3, 2, kFur);
        dog.rect(-21 + tuft * 6, bodyTop + 18, 4, 3 + tuft % 2, kOutline); // and hanging underneath
        dog.rect(-20 + tuft * 6, bodyTop + 18, 3, 2 + tuft % 2, kFur);
    }
    dog.rect(-20, bodyTop + 2, 30, 3, kFurLight); // Light along his back
    dog.rect(-14, bodyTop + 7, 12, 2, kFurLight);
    dog.rect(-4, bodyTop + 11, 8, 2, kFurLight);

    // Harness: a strap round the chest and one along the back, with the ring for the lead
    dog.rect(6, bodyTop, 4, 18, kHarness);
    dog.rect(9, bodyTop, 1, 18, kHarnessDark);
    dog.rect(-10, bodyTop + 1, 18, 2, kHarness);
    dog.rect(0, bodyTop - 3, 4, 4, kOutline);
    dog.rect(1, bodyTop - 2, 2, 2, kRing);

    // Near legs over the body
    if (move == RugglesMove::Leap)
    {
        dog.leg(10, -18, 12, 12, kFur);
        dog.leg(-18, -18, 12, -12, kFur);
    }
    else if (move == RugglesMove::Dig)
    {
        int scrape = (frames / 2) % 2 == 0 ? -2 : 5;
        dog.leg(10, -14 + lower, 10, scrape, kFur);
        dog.leg(-17, -16, 14, 1, kFur);
    }
    else
    {
        const int swing[4] = { -2, 8, 3, -6 };
        dog.leg(10, -16 + bob, 14, swing[cycle], kFur);
        dog.leg(-17, -16 + bob, 14, -swing[(cycle + 2) % 4], kFur);
    }

    // Head, muzzle and ears; digging, his nose goes right down into the hole
    int headX = move == RugglesMove::Dig ? 16 : 13;
    int headY = (move == RugglesMove::Dig ? -20 : -44) + bob;
    dog.outlined(headX - 4, headY + 6, 10, 14, kFur); // Ruff joining head to chest
    dog.outlined(headX, headY, 15, 14, kFur);
    dog.rect(headX + 1, headY + 1, 8, 2, kFurLight);
    dog.outlined(headX + 13, headY + 6, 7, 6, kFurDark); // Muzzle
    dog.rect(headX + 18, headY + 5, 3, 3, kOutline); // Nose
    dog.rect(headX + 1, headY - 5, 6, 7, kOutline); // Ear, up with a soft tip
    dog.rect(headX + 2, headY - 4, 4, 6, kFurDark);
    dog.rect(headX + 8, headY + 4, 3, 3, kOutline); // Eye
    dog.rect(headX + 8, headY + 4, 1, 1, RAYWHITE);
    if (move != RugglesMove::Dig)
    {
        dog.rect(headX + 14, headY + 12, 4, 4, kTongue); // Tongue out as he runs
    }
}

