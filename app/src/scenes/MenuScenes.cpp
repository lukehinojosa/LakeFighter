#include "MenuScenes.h"

#include <cmath>

#include <core/Config.h>
#include <engine/SceneManager.h>

#include "../stage/StageData.h"
#include "../ui/LakeBackdrop.h"

namespace
{
    const engine::SceneTransition kFade = engine::SceneTransition::fade(0.6f);
}

void TitleScene::onEnter()
{
    mLeaving = false;
    mLastMouse = GetMousePosition();
    buildMainMenu();
    mMenu.takeFeedback();
    mSounds.playBackground();
}

void TitleScene::startArcade(int stage)
{
    if (!mLeaving)
    {
        mLeaving = true;
        mSession.arcadeStage = stage;
        switchTo("arcade", kFade);
    }
}

void TitleScene::buildStageMenu()
{
    mInStageMenu = true;
    mStageNames.clear();
    const std::vector<std::string>& files = arcadeStageFiles();
    for (int index = 0; index < (int)files.size(); ++index)
    {
        StageData stage;
        std::string name = "Stage " + std::to_string(index + 1);
        if (loadStageFile(core::Config::findFile(files[index]), stage).empty() && !stage.name.empty())
        {
            name = std::to_string(index + 1) + "  " + stage.name;
        }
        mStageNames.push_back(name);
    }
    mLayout.top = 64.0f;
    mLayout.width = 136.0f;
    mMenu.clear();
    for (int index = 0; index < (int)mStageNames.size(); ++index)
    {
        mMenu.addAction(mStageNames[index], [this, index]() { startArcade(index); });
    }
    mMenu.addAction("Back", [this]() { mMenuSwitch = MenuSwitch::Main; });
}

void TitleScene::buildMainMenu()
{
    int selected = mInStageMenu ? 1 : 0; // Coming back from the stage select keeps it highlighted
    mInStageMenu = false;
    mLayout.top = 70.0f;
    mLayout.width = 112.0f;
    mMenu.clear();
    mMenu.addAction("Arcade", [this]() { startArcade(0); });
    mMenu.addAction("Stage select", [this]() { mMenuSwitch = MenuSwitch::Stages; });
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
    mMenu.addAction("Credits", [this]() {
        if (!mLeaving)
        {
            mLeaving = true;
            switchTo("party", engine::SceneTransition::fade(1.2f));
        }
    });
#ifndef __EMSCRIPTEN__
    mMenu.addAction("Quit", [this]() { requestQuit(); });
#endif
    mMenu.select(selected);
}

void TitleScene::onUpdate(double, double)
{
    ++mTick;
    MenuInput input = mInput.getMenuInput();
    input.confirm = input.confirm || mInput.menuConfirmPressed(); // Start works here too
    input.back = input.back && mInStageMenu;
    if (mMenu.update(input) == Menu::Result::Back)
    {
        mSounds.play("menu_back");
        mMenuSwitch = MenuSwitch::Main;
    }
    handleMenuMouse(mMenu, mLayout, mCanvas, mLastMouse);
    mSounds.playMenu(mMenu);

    // Rebuilt only after the menu is done with its items, since an action may be what asked
    if (mMenuSwitch == MenuSwitch::Main)
    {
        buildMainMenu();
    }
    else if (mMenuSwitch == MenuSwitch::Stages)
    {
        buildStageMenu();
    }
    if (mMenuSwitch != MenuSwitch::None)
    {
        mMenu.takeFeedback(); // Rebuilding the menu isn't the player moving through it
    }
    mMenuSwitch = MenuSwitch::None;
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

    drawMenu(mMenu, mInStageMenu ? "STAGE SELECT" : "MAIN MENU", mLayout, mTick);

    PadStyle style = mInput.getPadStyle();
    std::string hint = std::string(style == PadStyle::Keyboard ? "Arrows or WASD: move    " : "D-pad or stick: move    ") + confirmLabel(style) + ": select";
    drawCentredLabel(hint, PixelCanvas::HEIGHT - 14, Color{ 255, 240, 214, 255 });
    mCanvas.end();
}

void TitleScene::onDraw2D()
{
    mCanvas.present();
}
