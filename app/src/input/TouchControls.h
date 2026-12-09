#pragma once

#include <vector>

#include "InputTypes.h"

// One finger on the screen, in window pixels
struct TouchPoint
{
    int id = 0;
    float x = 0.0f;
    float y = 0.0f;
};

// On-screen controls for a phone or tablet: a stick that appears under the left thumb, attack buttons on the right
// and a pause button, or in menus a d-pad with OK and Back. Works out a direction and held buttons from the fingers
// each frame; drawing them is left to the screen.
class TouchControls
{
public:
    enum class Layout
    {
        Fight,
        Menu
    };

    struct Pad
    {
        float x = 0.0f; // Centre, in window pixels
        float y = 0.0f;
        float radius = 0.0f;
        Button button = Button::LS;
        const char* label = "";
        bool held = false;
    };

    static constexpr int TAP_FRAMES = 20; // A touch let go sooner than this, without wandering, is a tap

    void update(const std::vector<TouchPoint>& touches, float width, float height, Layout layout);

    // Shows the controls from the first touch on, and hides them again once a keyboard or controller is used
    void hide() { mVisible = false; }
    bool isVisible() const { return mVisible; }
    Layout getLayout() const { return mLayout; }

    int getDirection() const { return mDirection; }
    ButtonMask getHeld() const { return mHeld; }

    // A quick tap away from the controls this frame, such as on a menu item or to move a story along
    bool wasTapped() const { return mTapped; }
    float getTapX() const { return mTapX; }
    float getTapY() const { return mTapY; }

    // How far a finger away from the controls was dragged down this frame, in window pixels (negative is up)
    float getDragY() const { return mDragY; }

    const std::vector<Pad>& getPads() const { return mPads; }
    float getStickX() const { return mStickX; } // Where the stick's base is, which follows the thumb while it's down
    float getStickY() const { return mStickY; }
    float getKnobX() const { return mKnobX; }
    float getKnobY() const { return mKnobY; }
    float getStickRadius() const { return mStickRadius; }
    bool isStickHeld() const { return mStickId >= 0; }

private:
    struct Finger
    {
        int id = 0;
        float startX = 0.0f;
        float startY = 0.0f;
        float lastY = 0.0f;
        int frames = 0;
        bool wandered = false;
        bool onControl = false;
    };

    void arrange(float width, float height);
    bool startsStick(float x, float y) const;
    int padAt(float x, float y) const;

    bool mVisible = false;
    Layout mLayout = Layout::Menu;
    float mWidth = 0.0f;
    float mHeight = 0.0f;
    float mUnit = 0.0f;
    std::vector<Pad> mPads;
    std::vector<Finger> mFingers;

    int mStickId = -1;
    float mRestX = 0.0f;
    float mRestY = 0.0f;
    float mStickX = 0.0f;
    float mStickY = 0.0f;
    float mKnobX = 0.0f;
    float mKnobY = 0.0f;
    float mStickRadius = 0.0f;

    int mDirection = 5;
    ButtonMask mHeld = 0;
    bool mTapped = false;
    float mTapX = 0.0f;
    float mTapY = 0.0f;
    float mDragY = 0.0f;
};
