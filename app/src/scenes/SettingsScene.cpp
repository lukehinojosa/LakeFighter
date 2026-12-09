#include "SettingsScene.h"

#include <algorithm>
#include <string>

#include <raylib.h>

#include <engine/SceneManager.h>

#include "../ui/Hud.h"
#include "../ui/LakeBackdrop.h"

namespace
{
    const engine::SceneTransition kFade = engine::SceneTransition::fade(0.4f);
    const Color kDimText{ 190, 180, 210, 255 };
    const Color kTrack{ 44, 36, 70, 255 };
    const Color kFill{ 255, 200, 90, 255 };
    const char* const kSliderNames[] = { "Master volume", "Music", "Sound effects" };
    const int kBarWidth = 70;
}

void SettingsScene::onEnter()
{
    mLeaving = false;
    mDragging = -1;
    mLastMouse = GetMousePosition();
    mLayout = MenuLayout{};
    mLayout.top = 56.0f;
    mLayout.width = 236.0f;
    mMenu.clear();
    for (const char* name : kSliderNames)
    {
        mMenu.addAction(name, []() {});
    }
    mMenu.addAction("Input test", [this]() { leave("inputtest"); });
    mMenu.addAction("Controller details", [this]() { leave("controllertest"); });
    mMenu.addAction("Back", [this]() { leave("title"); });
}

void SettingsScene::onExit()
{
    mSession.settings.save();
}

void SettingsScene::leave(const char* scene)
{
    if (mLeaving)
    {
        return;
    }
    mLeaving = true;
    switchTo(scene, kFade);
}

int* SettingsScene::sliderValue(int slider)
{
    PlayerSettings& settings = mSession.settings;
    int* const values[] = { &settings.master, &settings.music, &settings.effects };
    return values[slider];
}

Rectangle SettingsScene::sliderBar(int slider) const
{
    Rectangle row = mLayout.row(slider);
    return Rectangle{ row.x + row.width - kBarWidth - 26, row.y + 3, (float)kBarWidth, row.height - 6 };
}

void SettingsScene::setSlider(int slider, int value)
{
    int* pValue = sliderValue(slider);
    value = std::clamp(value, 0, PlayerSettings::MAX_VOLUME);
    if (*pValue == value)
    {
        return;
    }
    *pValue = value;
    const PlayerSettings& settings = mSession.settings;
    mSounds.setVolumes(settings.masterLevel(), settings.musicLevel(), settings.effectsLevel());
    mSounds.play("menu_move"); // A sample of the new level; silent when effects are at zero, as they should be
}

void SettingsScene::onUpdate(double, double)
{
    ++mTick;
    if (mLeaving)
    {
        return;
    }
    MenuInput input = mInput.getMenuInput();
    if (input.back || IsMouseButtonPressed(MOUSE_BUTTON_RIGHT))
    {
        mSounds.play("menu_back");
        leave("title");
        return;
    }
    int selected = mMenu.getSelected();
    if (selected < SLIDER_COUNT && (input.left || input.right))
    {
        setSlider(selected, *sliderValue(selected) + (input.left ? -1 : 1));
        input.left = false;
        input.right = false;
    }

    // Clicking or dragging along a bar sets it to that spot
    Vector2 mouse = mCanvas.toCanvas(GetMousePosition());
    const TouchControls& touch = mInput.getTouch();
    bool tapped = touch.wasTapped();
    Vector2 point = tapped ? mCanvas.toCanvas(Vector2{ touch.getTapX(), touch.getTapY() }) : mouse;
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) || tapped)
    {
        for (int slider = 0; slider < SLIDER_COUNT; ++slider)
        {
            Rectangle bar = sliderBar(slider);
            Rectangle grab{ bar.x - 6, bar.y - 3, bar.width + 12, bar.height + 6 };
            if (CheckCollisionPointRec(point, grab))
            {
                mDragging = tapped ? -1 : slider;
                mMenu.select(slider);
                float along = (point.x - bar.x) / bar.width;
                setSlider(slider, (int)(along * PlayerSettings::MAX_VOLUME + 0.5f));
            }
        }
    }
    if (mDragging >= 0)
    {
        if (IsMouseButtonDown(MOUSE_BUTTON_LEFT))
        {
            Rectangle bar = sliderBar(mDragging);
            setSlider(mDragging, (int)((mouse.x - bar.x) / bar.width * PlayerSettings::MAX_VOLUME + 0.5f));
            return;
        }
        mDragging = -1;
        return;
    }

    mMenu.update(input);
    handleMenuMouse(mMenu, mLayout, mCanvas, mLastMouse, touch);
    mSounds.playMenu(mMenu);
}

void SettingsScene::onRenderOffscreen()
{
    mCanvas.begin();
    LakeBackdrop::draw(0.0f, (float)getTime());
    DrawRectangle(0, 0, PixelCanvas::WIDTH, PixelCanvas::HEIGHT, Fade(Color{ 8, 4, 20, 255 }, 0.5f));
    drawShadowTextCentred("SETTINGS", 24, kHudHighlight, 20);
    drawMenu(mMenu, "SOUND AND CONTROLS", mLayout, mTick);
    for (int slider = 0; slider < SLIDER_COUNT; ++slider)
    {
        Rectangle bar = sliderBar(slider);
        int value = *sliderValue(slider);
        float fill = (float)value / PlayerSettings::MAX_VOLUME;
        DrawRectangleRec(bar, kTrack);
        DrawRectangle((int)bar.x, (int)bar.y, (int)(bar.width * fill + 0.5f), (int)bar.height, slider == mMenu.getSelected() ? kFill : Fade(kFill, 0.6f));
        DrawRectangleLinesEx(Rectangle{ bar.x - 1, bar.y - 1, bar.width + 2, bar.height + 2 }, 1.0f, Color{ 90, 74, 120, 255 });
        std::string amount = value == 0 ? "Off" : std::to_string(value * 10) + "%";
        drawShadowText(amount, (int)(bar.x + bar.width + 5), (int)bar.y - 2, kHudText);
    }
    drawShadowTextCentred("Left and right change a slider, or click along it", PixelCanvas::HEIGHT - 14, kDimText);
    mCanvas.end();
}

void SettingsScene::onDraw2D()
{
    mCanvas.present();
}
