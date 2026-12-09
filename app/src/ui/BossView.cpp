#include "BossView.h"

#include <algorithm>
#include <cmath>

#include <raylib.h>

#include "../boss/Researcher.h"
#include "FighterView.h"
#include "Hud.h"
#include "LakeBackdrop.h"
#include "PixelCanvas.h"
#include "ResearcherView.h"

namespace
{
    const Color kGlove{ 96, 150, 220, 255 };
    const Color kGloveDark{ 52, 88, 150, 255 };
    const Color kBag{ 230, 236, 242, 150 };
    const Color kBagEdge{ 250, 252, 255, 220 };
    const Color kStagger{ 250, 150, 60, 255 };
    const Color kPvc{ 236, 238, 232, 255 };
    const Color kPvcDark{ 150, 150, 140, 255 };
    const Color kString{ 230, 120, 60, 255 };
    const Color kBoard{ 150, 104, 60, 255 };
    const Color kBoardDark{ 96, 64, 36, 255 };

    StageView viewFor(float cameraX)
    {
        StageView view;
        view.cameraX = std::round(cameraX);
        return view;
    }

    // Upright, fingers hanging down toward the floor; spread opens them for a grab
    void drawHangingHand(Vector2 bottom, bool spread, bool flash)
    {
        int palmW = 36;
        int palmH = 20;
        int palmX = (int)bottom.x - palmW / 2;
        int palmY = (int)bottom.y - 30;
        DrawRectangle(palmX - 1, palmY - 1, palmW + 2, palmH + 2, kGloveDark);
        DrawRectangle(palmX, palmY, palmW, palmH, flash ? RAYWHITE : kGlove);
        int gap = spread ? 10 : 8;
        int firstX = (int)bottom.x - (3 * gap) / 2 - 3;
        for (int finger = 0; finger < 4; ++finger)
        {
            int x = firstX + finger * gap;
            int length = finger == 0 || finger == 3 ? 9 : 12;
            DrawRectangle(x - 1, palmY + palmH - 1, 8, length + 1, kGloveDark);
            DrawRectangle(x, palmY + palmH, 6, length - 1, flash ? RAYWHITE : kGlove);
        }
        DrawRectangle(palmX + 4, palmY + 3, palmW - 8, 2, Fade(RAYWHITE, 0.35f)); // A shine across the nitrile
    }

    // Lying flat on the floor, palm down
    void drawFlatHand(Vector2 bottom, bool flash)
    {
        int width = (int)TransectBoss::FLAT_WIDTH;
        int x = (int)bottom.x - width / 2;
        int y = (int)bottom.y - 12;
        int cuffY = (int)bottom.y - (int)TransectBoss::FLAT_HEIGHT;
        DrawRectangle((int)bottom.x - 13, cuffY - 1, 26, (int)TransectBoss::FLAT_HEIGHT - 10, kGloveDark);
        DrawRectangle((int)bottom.x - 12, cuffY, 24, (int)TransectBoss::FLAT_HEIGHT - 12, flash ? RAYWHITE : kGlove);
        DrawRectangle((int)bottom.x - 12, cuffY, 24, 3, kGloveDark); // The glove's cuff
        DrawRectangle(x - 1, y - 1, width + 2, 13, kGloveDark);
        DrawRectangle(x, y, width, 12, flash ? RAYWHITE : kGlove);
        for (int knuckle = 0; knuckle < 4; ++knuckle)
        {
            DrawRectangle(x + 6 + knuckle * 11, y + 2, 7, 3, kGloveDark);
        }
    }

    // Sideways along the floor with the fingers reaching ahead, for a sweeping grab
    void drawReachingHand(Vector2 bottom, int direction, bool flash)
    {
        int palmW = 26;
        int palmX = (int)bottom.x - palmW / 2;
        int top = (int)bottom.y - 22;
        DrawRectangle(palmX - 1, top - 1, palmW + 2, 23, kGloveDark);
        DrawRectangle(palmX, top, palmW, 22, flash ? RAYWHITE : kGlove);
        int tipX = direction > 0 ? palmX + palmW : palmX - 12;
        for (int finger = 0; finger < 4; ++finger)
        {
            int y = top + 1 + finger * 5;
            DrawRectangle(tipX - 1, y - 1, 13, 5, kGloveDark);
            DrawRectangle(tipX, y, 12 - (finger == 3 ? 4 : 0), 3, flash ? RAYWHITE : kGlove);
        }
    }

    // A closed fist over the sample bag the player is stuck in
    void drawSampleBag(Vector2 bottom, float progress, int uiTick)
    {
        int width = 48;
        int height = 50;
        int x = (int)bottom.x - width / 2;
        int y = (int)bottom.y - height;
        DrawRectangle(x, y, width, height, kBag);
        DrawRectangleLines(x, y, width, height, kBagEdge);
        DrawRectangle(x + 2, y + 6, width - 4, 11, Color{ 250, 250, 250, 230 });
        DrawText("SAMPLE", (int)bottom.x - MeasureText("SAMPLE", 10) / 2, y + 7, 10, Color{ 60, 60, 80, 255 });
        DrawEllipse((int)bottom.x, y + 34, 11, 14, Fade(Color{ 178, 150, 72, 255 }, 0.7f)); // Lampsilis inside

        int fistX = (int)bottom.x - 14;
        int fistY = y - 14;
        DrawRectangle(fistX - 1, fistY - 1, 30, 18, kGloveDark);
        DrawRectangle(fistX, fistY, 28, 16, kGlove);

        // Mash prompt with how close the player is to getting out
        int bob = (uiTick / 6) % 2;
        drawShadowText("MASH!", (int)bottom.x - MeasureText("MASH!", 10) / 2, fistY - 26 - bob, kHudWarning);
        int barW = 36;
        int barX = (int)bottom.x - barW / 2;
        DrawRectangle(barX - 1, fistY - 12, barW + 2, 5, kHudShadow);
        DrawRectangle(barX, fistY - 11, (int)std::round(barW * progress), 3, kHudHighlight);
    }

    // Rings spreading in the water at the edge the swipe will come from, at the height it will come in
    // Ruggles barking just off screen: dust kicked up at the height he will come in at, and the way he will run
    void drawRugglesComing(const BossHand& hand, const StageView& view)
    {
        int edgeX = hand.side < 0 ? 0 : PixelCanvas::WIDTH;
        int inward = hand.side < 0 ? 1 : -1;
        float height = hand.swipeHigh ? TransectBoss::SWIPE_HIGH_Y : 0.0f;
        int y = (int)view.toScreen(0.0f, height + TransectBoss::SWIPE_HEIGHT / 2).y;
        for (int puff = 0; puff < 4; ++puff)
        {
            float life = (float)((hand.frames * 2 + puff * 9) % 36) / 36.0f;
            int px = edgeX + inward * (2 + (int)(life * 16.0f));
            int py = y + 6 - (int)(life * 10.0f) + (puff % 2) * 4;
            float radius = 3.0f + life * 4.0f;
            DrawCircle(px, py, radius, Fade(Color{ 214, 190, 150, 255 }, 0.7f * (1.0f - life)));
        }

        const char* bark = "WOOF!";
        int barkWidth = MeasureText(bark, 10);
        int jolt = (hand.frames / 5) % 2;
        int barkX = hand.side < 0 ? 4 + jolt : PixelCanvas::WIDTH - 4 - barkWidth - jolt;
        drawShadowText(bark, barkX, y - 22, kHudWarning);

        if ((hand.frames / 6) % 2 == 0)
        {
            float tip = (float)(edgeX + inward * 26);
            float back = (float)(edgeX + inward * 18);
            Vector2 a{ tip, (float)y };
            Vector2 b{ back, (float)y - 5.0f };
            Vector2 c{ back, (float)y + 5.0f };
            if (inward > 0)
            {
                DrawTriangle(a, b, c, kHudWarning);
            }
            else
            {
                DrawTriangle(a, c, b, kHudWarning);
            }
        }
    }

    // Sand thrown back from where Ruggles digs
    void drawDigging(Vector2 bottom, int facing, int frames)
    {
        DrawEllipse((int)bottom.x + facing * 18, (int)bottom.y, 9.0f, 3.0f, Color{ 150, 116, 74, 255 });
        for (int clod = 0; clod < 5; ++clod)
        {
            float life = (float)((frames * 3 + clod * 7) % 20) / 20.0f;
            float dx = -(float)facing * (6.0f + life * 26.0f + (float)clod * 2.0f);
            float dy = -life * 22.0f + life * life * 26.0f;
            DrawRectangle((int)(bottom.x + (float)facing * 16.0f + dx), (int)(bottom.y - 4.0f + dy), 2, 2, Color{ 196, 160, 110, 255 });
        }
    }

    // A square PVC sampling frame with strings across it, standing on its edge in the sand
    void drawQuadrat(const Quadrat& quadrat, const StageView& view)
    {
        Vector2 bottom = view.toScreen(quadrat.x, quadrat.y);
        int width = (int)TransectBoss::QUADRAT_WIDTH;
        int height = (int)TransectBoss::QUADRAT_HEIGHT;
        int x = (int)bottom.x - width / 2;
        int y = (int)bottom.y - height;
        DrawRectangleLinesEx(Rectangle{ (float)x + 5, (float)y - 4, (float)width, (float)height }, 1.0f, kPvcDark); // Far side
        for (int string = 1; string < 4; ++string)
        {
            int sx = x + string * width / 4;
            DrawLine(sx, y, sx + 5, y - 4, kString);
            DrawLine(sx, y + 1, sx, y + height - 1, Fade(kString, 0.8f));
        }
        DrawLine(x, y + height / 2, x + width, y + height / 2, Fade(kString, 0.8f));
        DrawRectangleLinesEx(Rectangle{ (float)x, (float)y, (float)width, (float)height }, 2.0f, kPvc);
        DrawLine(x + width, y, x + width + 5, y - 4, kPvc);
        DrawLine(x, y, x + 5, y - 4, kPvc);
    }

    void drawClipboard(const Clipboard& clipboard, const StageView& view)
    {
        Vector2 at = view.toScreen(clipboard.x, clipboard.y);
        if (clipboard.landed)
        {
            // Lying on the sand with its pages up
            DrawRectangle((int)at.x - 15, (int)at.y - 4, 30, 4, kBoardDark);
            DrawRectangle((int)at.x - 14, (int)at.y - 4, 28, 3, kBoard);
            DrawRectangle((int)at.x - 12, (int)at.y - 6, 24, 2, RAYWHITE);
            DrawRectangle((int)at.x - 15, (int)at.y - 7, 5, 3, GRAY);
            return;
        }
        Vector2 centre{ at.x, at.y - 14.0f };
        DrawRectanglePro(Rectangle{ centre.x, centre.y, 24, 30 }, Vector2{ 12, 15 }, clipboard.angle, kBoardDark);
        DrawRectanglePro(Rectangle{ centre.x, centre.y, 22, 28 }, Vector2{ 11, 14 }, clipboard.angle, kBoard);
        DrawRectanglePro(Rectangle{ centre.x, centre.y, 18, 22 }, Vector2{ 9, 9 }, clipboard.angle, RAYWHITE);
        DrawRectanglePro(Rectangle{ centre.x, centre.y, 8, 4 }, Vector2{ 4, 15 }, clipboard.angle, GRAY);
    }

    void drawStaggerMeter(const TransectBoss& boss, const BossHand& hand, const StageView& view, int uiTick)
    {
        bool staggered = hand.state == HandState::Staggered;
        if (hand.stagger <= 0 && !staggered)
        {
            return;
        }
        if (hand.state == HandState::Withdrawn || hand.state == HandState::Holding)
        {
            return;
        }
        float ratio = staggered ? 1.0f : (float)hand.stagger / (float)std::max(1, boss.getData().staggerMax);
        Vector2 top = view.toScreen(hand.x, hand.y + TransectBoss::HAND_HEIGHT);
        int width = 30;
        int x = (int)top.x - width / 2;
        int y = (int)top.y - 8;
        DrawRectangle(x - 1, y - 1, width + 2, 4, kHudShadow);
        bool blink = staggered && (uiTick / 6) % 2 == 0;
        DrawRectangle(x, y, (int)std::round(width * ratio), 2, blink ? RAYWHITE : kStagger);
    }

    void drawDazedStars(Vector2 centre, int uiTick)
    {
        for (int star = 0; star < 3; ++star)
        {
            float angle = (float)uiTick * 0.08f + (float)star * 2.094f;
            int sx = (int)std::round(centre.x + std::cos(angle) * 14.0f);
            int sy = (int)std::round(centre.y + std::sin(angle) * 4.0f);
            DrawRectangle(sx - 1, sy - 1, 3, 3, kHudHighlight);
        }
    }
}

void drawBossBehind(const TransectBoss& boss, float cameraX, int uiTick)
{
    StageView view = viewFor(cameraX);

    // Transect tape stretched along the beach, marked every half metre
    int tapeY = (int)view.floorY - 6;
    DrawRectangle(0, tapeY, PixelCanvas::WIDTH, 2, Color{ 240, 210, 70, 255 });
    int offset = (int)std::round(cameraX) % 24;
    for (int x = -offset; x < PixelCanvas::WIDTH; x += 24)
    {
        DrawRectangle(x, tapeY, 1, 2, Color{ 60, 50, 30, 255 });
    }

    ResearcherPose pose = researcherPoseFor(boss);
    ResearcherShoulders shoulders = drawResearcher(pose, view.toScreen(pose.x, 0.0f).x, uiTick);

    for (int index = 0; index < TransectBoss::HAND_COUNT; ++index)
    {
        const BossHand& hand = boss.getHand(index);
        if (hand.state == HandState::SmackAim)
        {
            // The shadow darkens and spreads as the hand gets ready to come down
            float t = std::min(1.0f, (float)hand.frames / (float)std::max(1, boss.getData().smackTelegraph));
            Vector2 floor = view.toScreen(hand.targetX, 0.0f);
            float radius = (5.0f + (boss.getData().smackWidth / 2 - 5.0f) * t);
            DrawEllipse((int)floor.x, (int)floor.y, radius, 2.0f + 2.0f * t, Fade(BLACK, 0.2f + 0.35f * t));
        }
        if (hand.state == HandState::SwipeWindup)
        {
            drawRugglesComing(hand, view);
        }

        // The arm reaches from his shoulder to the hand, unless it's resting in the water at his side
        bool resting = hand.side < 0 ? pose.leftArmResting : pose.rightArmResting;
        if (!resting)
        {
            Vector2 shoulder = hand.side < 0 ? shoulders.left : shoulders.right;
            float wristY = hand.y + (hand.state == HandState::Holding ? 64.0f : 28.0f);
            drawResearcherArm(shoulder, view.toScreen(hand.x, wristY));
        }
    }

    // The shadow of a quadrat about to land
    const Quadrat& quadrat = boss.getQuadrat();
    if (quadrat.state == QuadratState::Warning || quadrat.state == QuadratState::Falling)
    {
        float t = quadrat.state == QuadratState::Falling ? 1.0f : std::min(1.0f, (float)quadrat.frames / (float)std::max(1, boss.getData().quadratWarn));
        Vector2 floor = view.toScreen(quadrat.x, 0.0f);
        float radius = 6.0f + (TransectBoss::QUADRAT_WIDTH / 2 - 6.0f) * t;
        bool letGo = quadrat.state == QuadratState::Falling || quadrat.frames >= boss.getData().quadratWarn - 20;
        DrawEllipse((int)floor.x, (int)floor.y, radius, 2.0f + 2.0f * t, Fade(BLACK, 0.2f + 0.35f * t));
        if (letGo && (uiTick / 3) % 2 == 0)
        {
            DrawEllipseLines((int)floor.x, (int)floor.y, radius + 1.0f, 3.0f + 2.0f * t, kHudWarning); // About to drop
        }
    }
}

void drawBossHands(const TransectBoss& boss, float cameraX, int uiTick, bool showBoxes)
{
    StageView view = viewFor(cameraX);
    const Quadrat& quadrat = boss.getQuadrat();
    if (quadrat.state == QuadratState::Warning)
    {
        // Lowered on a line before it's let go
        Vector2 top = view.toScreen(quadrat.x, quadrat.y + TransectBoss::QUADRAT_HEIGHT);
        DrawLine((int)top.x + 2, 0, (int)top.x + 2, (int)top.y - 4, Fade(RAYWHITE, 0.7f));
    }
    if (quadrat.state != QuadratState::None)
    {
        drawQuadrat(quadrat, view);
    }
    if (boss.getClipboard().active)
    {
        drawClipboard(boss.getClipboard(), view);
    }
    for (int index = 0; index < TransectBoss::HAND_COUNT; ++index)
    {
        const BossHand& hand = boss.getHand(index);
        Vector2 bottom = view.toScreen(hand.x, hand.y);
        bool flash = hand.hitFlash > 0;
        switch (hand.state)
        {
        case HandState::SmackFlat:
        case HandState::Staggered:
            drawFlatHand(bottom, flash);
            if (hand.state == HandState::Staggered)
            {
                drawDazedStars(view.toScreen(hand.x, hand.y + 18.0f), uiTick);
            }
            break;
        case HandState::GrabSweep:
            drawReachingHand(bottom, hand.sweepDirection, flash);
            break;
        case HandState::SwipeAcross:
        case HandState::SwipeLeave:
            drawRuggles(bottom, hand.sweepDirection, hand.swipeHigh && hand.state == HandState::SwipeAcross ? RugglesMove::Leap : RugglesMove::Run, uiTick, flash);
            break;
        case HandState::SwipePause:
            if (hand.y <= 0.0f)
            {
                drawDigging(bottom, hand.sweepDirection, uiTick);
            }
            drawRuggles(bottom, hand.sweepDirection, hand.y > 0.0f ? RugglesMove::Leap : RugglesMove::Dig, uiTick, flash);
            break;
        case HandState::SwipeWindup:
        case HandState::Withdrawn:
            break; // Off screen
        case HandState::Open:
            drawReachingHand(bottom, hand.sweepDirection, flash);
            break;
        case HandState::Holding:
            drawSampleBag(bottom, boss.getEscapeProgress(), uiTick);
            break;
        default:
            drawHangingHand(bottom, hand.state == HandState::GrabLower, flash);
            break;
        }
        drawStaggerMeter(boss, hand, view, uiTick);
        if (showBoxes)
        {
            Rect hurt = boss.getHurtbox(index);
            if (hurt.right > hurt.left)
            {
                DrawRectangleLinesEx(view.toScreen(hurt), 1.0f, Color{ 80, 160, 255, 255 });
            }
        }
    }
}

void drawBossHud(const TransectBoss& boss, const Fighter& player, int score, int tick)
{
    const float barWidth = 150.0f;
    drawHealthBar(8.0f, 6.0f, barWidth, (float)player.getHealth() / player.getMaxHealth(), true, player.getData().name.c_str());
    float bossX = PixelCanvas::WIDTH - 8.0f - barWidth;
    drawHealthBar(bossX, 6.0f, barWidth, (float)boss.getHealth() / boss.getMaxHealth(), false, "The Transect");
    drawMeterBar(8.0f, PixelCanvas::HEIGHT - 8.0f, 72.0f, player.getMeter(), false, tick);
    std::string line = TextFormat("SCORE %06d", score);
    drawShadowText(line, PixelCanvas::WIDTH - 8 - MeasureText(line.c_str(), 10), 27, kHudText);
}
