#include "MenuScenes.h"

#include <cmath>

#include <core/Config.h>
#include <engine/SceneManager.h>

#include "../stage/StageData.h"
#include "../ui/LakeBackdrop.h"
#include "../ui/TitleIntro.h"

namespace
{
    const engine::SceneTransition kFade = engine::SceneTransition::fade(0.6f);
}

void TitleScene::onLoad()
{
    mLogo = LoadTexture("assets/images/logo.png");
    SetTextureFilter(mLogo, TEXTURE_FILTER_POINT);
}

void TitleScene::onUnload()
{
    if (mLogo.id != 0)
    {
        UnloadTexture(mLogo);
        mLogo = Texture2D{};
    }
}

float TitleScene::introSeconds() const
{
    if (!mIntroPlaying)
    {
        return TitleIntro::END;
    }
    float music = mSounds.getBackgroundSeconds();
    return music >= 0.0f ? music : (float)(GetTime() - mIntroStart); // Keeps time by itself when there's no sound
}

void TitleScene::onEnter()
{
    if (!mIntroSeen)
    {
        mIntroSeen = true;
        mIntroPlaying = true;
        mIntroStart = GetTime();
    }
    mLeaving = false;
    mLastMouse = GetMousePosition();
    mSession.players = 1; // Back to one person with every device
    mInput.setDevice(InputDevice{});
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
    mPage = Page::Stages;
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
    mLayout.top = 76.0f;
    mLayout.width = 136.0f;
    mMenu.clear();
    for (int index = 0; index < (int)mStageNames.size(); ++index)
    {
        mMenu.addAction(mStageNames[index], [this, index]() { startArcade(index); });
    }
    mMenu.addAction("Back", [this]() { mMenuSwitch = MenuSwitch::Main; });
}

void TitleScene::leaveFor(const char* scene)
{
    if (!mLeaving)
    {
        mLeaving = true;
        switchTo(scene, kFade);
    }
}

void TitleScene::buildTrainingMenu()
{
    mPage = Page::Training;
    mLayout.top = 76.0f;
    mLayout.width = 112.0f;
    mMenu.clear();
    mMenu.addAction("Skirmish", [this]() { leaveFor("skirmish"); });
    mMenu.addAction("Dummy", [this]() { leaveFor("training"); });
    mMenu.addAction("Dojo", [this]() { leaveFor("dojo"); });
    mMenu.addAction("Back", [this]() { mMenuSwitch = MenuSwitch::Main; });
}

void TitleScene::buildMainMenu()
{
    int selected = mPage == Page::Stages ? 1 : (mPage == Page::Training ? 3 : 0); // Coming back keeps the submenu highlighted
    mPage = Page::Main;
    mLayout.top = 76.0f;
    mLayout.width = 112.0f;
    mMenu.clear();
    mMenu.addAction("Arcade", [this]() { startArcade(0); });
    mMenu.addAction("Stage select", [this]() { mMenuSwitch = MenuSwitch::Stages; });
    mMenu.addAction("Multiplayer", [this]() {
        if (!mLeaving)
        {
            mLeaving = true;
            switchTo("multiplayer", kFade);
        }
    });
    mMenu.addAction("Training", [this]() { mMenuSwitch = MenuSwitch::Training; });
    mMenu.addAction("Settings", [this]() {
        if (!mLeaving)
        {
            mLeaving = true;
            switchTo("settings", engine::SceneTransition::fade(0.4f));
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
    if (mIntroPlaying)
    {
        bool skip = input.up || input.down || input.left || input.right || input.confirm || input.back || IsMouseButtonPressed(MOUSE_BUTTON_LEFT) ||
                    mInput.getTouch().wasTapped();
        if (skip || introSeconds() >= TitleIntro::END)
        {
            mIntroPlaying = false;
            mLastMouse = GetMousePosition();
        }
        return; // The menu waits until its card is in place
    }
    input.back = input.back && mPage != Page::Main;
    if (mMenu.update(input) == Menu::Result::Back)
    {
        mSounds.play("menu_back");
        mMenuSwitch = MenuSwitch::Main;
    }
    handleMenuMouse(mMenu, mLayout, mCanvas, mLastMouse, mInput.getTouch());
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
    else if (mMenuSwitch == MenuSwitch::Training)
    {
        buildTrainingMenu();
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

    TitlePose pose = TitleIntro::poseAt(introSeconds(), (float)mLogo.height);
    if (mLogo.id != 0)
    {
        float width = (float)mLogo.width * pose.logoScale;
        float height = (float)mLogo.height * pose.logoScale;
        Rectangle place{ std::round(pose.logoCentreX - width / 2), std::round(pose.logoCentreY - height / 2), std::round(width), std::round(height) };
        DrawTexturePro(mLogo, Rectangle{ 0, 0, (float)mLogo.width, (float)mLogo.height }, place, Vector2{}, 0.0f, WHITE);
    }
    else
    {
        const char* title = "LAKE FIGHTER";
        int x = (PixelCanvas::WIDTH - MeasureText(title, 20)) / 2;
        DrawText(title, x + 1, 33, 20, Color{ 40, 30, 60, 255 });
        DrawText(title, x, 32, 20, Color{ 255, 240, 200, 255 });
    }

    if (pose.cardOffset < (float)PixelCanvas::HEIGHT)
    {
        MenuLayout layout = mLayout;
        layout.top += std::round(pose.cardOffset);
        drawMenu(mMenu, mPage == Page::Stages ? "STAGE SELECT" : (mPage == Page::Training ? "TRAINING" : "MAIN MENU"), layout, mTick);
    }

    PadStyle style = mInput.getPadStyle();
    std::string hint = std::string(style == PadStyle::Keyboard ? "Arrows or WASD: move    " : "D-pad or stick: move    ") + confirmLabel(style) + ": select";
    drawCentredLabel(hint, PixelCanvas::HEIGHT - 14, Fade(Color{ 255, 240, 214, 255 }, pose.hintAlpha));
    mCanvas.end();
}

void TitleScene::onDraw2D()
{
    mCanvas.present();
}
