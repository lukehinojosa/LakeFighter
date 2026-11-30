#include "TrainingScene.h"

#include <cmath>
#include <string>

#include <raylib.h>

void TrainingScene::onEnter()
{
    ++mSession.trainingVisits;
    mInput.resetTicks();
    mInput.takeGamepadLost(); // A controller unplugged back on the title screen is old news
    mDisplay.clear();
    mTicks = 0;
}

void TrainingScene::onResume()
{
    mInput.resetTicks();
}

void TrainingScene::onFixedUpdate(double)
{
    mInput.sampleTick();
    mDisplay.record(mInput.getCurrent());
    ++mTicks;
}

void TrainingScene::onUpdate(double, double)
{
    if (mInput.takeGamepadLost())
    {
        push("pause", std::string("Controller disconnected"));
    }
    else if (mInput.pressedThisFrame(Button::Start))
    {
        push("pause");
    }
}

void TrainingScene::onDraw2D()
{
    const int width = GetScreenWidth();
    const int height = GetScreenHeight();
    const int floorY = height - 150;

    DrawRectangleGradientV(0, 0, width, floorY, { 30, 110, 140, 255 }, { 8, 40, 64, 255 });
    float time = (float)getTime();
    for (int ray = 0; ray < 6; ++ray)
    {
        float x = width * (0.1f + ray * 0.17f) + std::sin(time * 0.4f + ray) * 30.0f;
        DrawTriangle({ x - 20.0f, 0.0f }, { x - 140.0f, (float)floorY }, { x + 60.0f, (float)floorY }, Fade(WHITE, 0.035f));
    }
    DrawRectangleGradientV(0, floorY, width, height - floorY, { 120, 105, 70, 255 }, { 60, 50, 35, 255 });

    DrawText("TRAINING", 24, 20, 32, RAYWHITE);
    int pad = mInput.getGamepad();
    std::string device = pad >= 0 ? std::string("Controller: ") + GetGamepadName(pad) : "Keyboard (plug in a controller any time)";
    DrawText(device.c_str(), 24, 60, 18, Fade(RAYWHITE, 0.8f));
    DrawText("Move: WASD or arrows   Shell: U I O   Foot: J K L   Throw: Space   Pause: Esc", 24, 86, 16, Fade(RAYWHITE, 0.6f));
    DrawText("Pad: d-pad or stick   Shell: X Y RB   Foot: A B RT   Throw: LB   Pause: Start", 24, 108, 16, Fade(RAYWHITE, 0.6f));

    std::string stats = TextFormat("%.0f Hz sim   %d fps   tick %lld", 1.0 / getFixedDt(), GetFPS(), mTicks);
    DrawText(stats.c_str(), width - MeasureText(stats.c_str(), 16) - 20, 24, 16, Fade(RAYWHITE, 0.6f));

    mDisplay.drawHistory({ (float)width - 210.0f, 60.0f });
    mDisplay.drawLive(mInput.getCurrent(), { 20.0f, (float)height - 145.0f });
}
