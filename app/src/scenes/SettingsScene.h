#pragma once

#include <engine/Scene.h>

#include "../Session.h"
#include "../audio/SoundBank.h"
#include "../input/PlayerInput.h"
#include "../ui/Menu.h"
#include "../ui/MenuView.h"
#include "../ui/PixelCanvas.h"

// Settings from the title: master, music and sound effect volume sliders, the input test, and the controller details
// screen. Volumes apply as they change and are saved on the way out.
class SettingsScene : public engine::Scene
{
public:
    SettingsScene(Session& session, PlayerInput& input, PixelCanvas& canvas, SoundBank& sounds)
        : mSession(session), mInput(input), mCanvas(canvas), mSounds(sounds)
    {
    }

private:
    static constexpr int SLIDER_COUNT = 3;

    void onEnter() override;
    void onExit() override;
    void onUpdate(double frameDt, double alpha) override;
    void onRenderOffscreen() override;
    void onDraw2D() override;

    int* sliderValue(int slider);
    Rectangle sliderBar(int slider) const;
    void setSlider(int slider, int value);
    void leave(const char* scene);

    Session& mSession;
    PlayerInput& mInput;
    PixelCanvas& mCanvas;
    SoundBank& mSounds;

    Menu mMenu;
    MenuLayout mLayout;
    Vector2 mLastMouse{};
    int mDragging = -1; // The slider the mouse is dragging, if any
    int mTick = 0;
    bool mLeaving = false;
};
