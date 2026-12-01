#include "MenuScenes.h"

#include <cmath>

#include <engine/SceneManager.h>

#include "../ui/LakeBackdrop.h"

namespace
{
    const engine::SceneTransition kFade = engine::SceneTransition::fade(0.6f);
}

void TitleScene::onEnter()
{
    mLeaving = false;
    mLastMouse = GetMousePosition();
    mLayout.top = 70.0f;
    mLayout.width = 112.0f;
    mMenu.clear();
    mMenu.addAction("Arcade", [this]() {
        if (!mLeaving)
        {
            mLeaving = true;
            switchTo("arcade", kFade);
        }
    });
    mMenu.addAction("Skirmish", [this]() {
        if (!mLeaving)
        {
            mLeaving = true;
            switchTo("skirmish", kFade);
        }
    });
    mMenu.addAction("Training", [this]() {
        if (!mLeaving)
        {
            mLeaving = true;
            switchTo("training", kFade);
        }
    });
    mMenu.addAction("Controller test", [this]() {
        if (!mLeaving)
        {
            mLeaving = true;
            switchTo("controllertest", engine::SceneTransition::fade(0.4f));
        }
    });
#ifndef __EMSCRIPTEN__
    mMenu.addAction("Quit", [this]() { requestQuit(); });
#endif
}

void TitleScene::onUpdate(double, double)
{
    ++mTick;
    MenuInput input = mInput.getMenuInput();
    input.confirm = input.confirm || mInput.menuConfirmPressed(); // Start works here too
    input.back = false;
    mMenu.update(input);
    handleMenuMouse(mMenu, mLayout, mCanvas, mLastMouse);
}

void TitleScene::onRenderOffscreen()
{
    mCanvas.begin();
    // One pixel every two 60 Hz steps: an even cadence keeps it smooth, where slower pans show each pixel step
    float pan = (float)std::floor(GetTime() * 30.0);
    LakeBackdrop::draw(pan, (float)GetTime());

    const char* title = "LAKE FIGHTER";
    int x = (PixelCanvas::WIDTH - MeasureText(title, 20)) / 2;
    DrawText(title, x + 1, 33, 20, Color{ 40, 30, 60, 255 });
    DrawText(title, x, 32, 20, Color{ 255, 240, 200, 255 });

    drawMenu(mMenu, "MAIN MENU", mLayout, mTick);

    PadStyle style = mInput.getPadStyle();
    std::string hint = std::string(style == PadStyle::Keyboard ? "Arrows or WASD: move    " : "D-pad or stick: move    ") + confirmLabel(style) + ": select";
    drawCentredLabel(hint, PixelCanvas::HEIGHT - 14, Color{ 255, 240, 214, 255 });
    mCanvas.end();
}

void TitleScene::onDraw2D()
{
    mCanvas.present();
}
