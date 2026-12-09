#pragma once

#include <array>
#include <utility>

#include <engine/InputSystem.h>

#include "Bindings.h"
#include "InputBuffer.h"
#include "InputDevice.h"
#include "InputTypes.h"
#include "MenuInput.h"
#include "TouchControls.h"

// One player's controls: keyboard, one controller and the touch screen, read through their bindings. Gameplay reads it once per
// fixed step through sampleTick(); menus read it once per frame.
class PlayerInput;

// Every player's input on this machine, P1 first
using PlayerInputs = std::array<PlayerInput*, 4>;

class PlayerInput
{
public:
    explicit PlayerInput(const engine::InputSystem& system) : mSystem(system), mBindings(Bindings::defaults()) {}

    void setBindings(Bindings bindings) { mBindings = std::move(bindings); }
    const Bindings& getBindings() const; // The ones in use: a keyboard half's own, or the configured ones

    // Keeps this player to one device, so two players don't read each other's controls
    void setDevice(InputDevice device);
    const InputDevice& getDevice() const { return mDevice; }

    // Once per frame before any scene runs: follows controllers being plugged in and out, and remembers presses
    // that start and end between two fixed steps
    void beginFrame();

    // At the start of each fixed step that uses input: records one frame into the buffer
    void sampleTick();

    // Each step the player is in control of a fighter, so the touch screen shows the fight controls rather than
    // the menu ones
    void markFighting();

    // After a pause or a scene change, so buttons held through it don't count as fresh presses
    void resetTicks();

    const InputFrame& getCurrent() const { return mCurrent; }

    // Whether this step's direction came from the left stick rather than the d-pad or keys, and where the stick was
    bool isCurrentFromStick() const { return mCurrentFromStick; }
    Vector2 getCurrentStick() const { return mCurrentStick; }
    const InputBuffer& getBuffer() const { return mBuffer; }

    // For menus, which run once per frame rather than once per step
    bool pressedThisFrame(Button button) const { return (mFramePressed & maskOf(button)) != 0; }

    // Enter, Space, the controller's Start, or OK or pause on the touch screen: the "press start" of a title screen
    bool menuConfirmPressed() const;

    // Menu navigation for this frame: the d-pad, stick, arrows or WASD move (repeating while held), A, Enter or
    // Space confirm, and B, Escape or Backspace go back. On Nintendo controllers the face buttons follow Nintendo's habit.
    const MenuInput& getMenuInput() const { return mMenu; }

    // The controller this player uses, or -1 when only the keyboard is available
    int getGamepad() const { return mGamepad; }

    const engine::InputSystem& getSystem() const { return mSystem; }

    // Whose button names to show: Touch while the on-screen controls are up, else the controller's maker, or
    // Keyboard without one
    PadStyle getPadStyle() const;

    // True once after this player's controller is unplugged, so gameplay can pause
    bool takeGamepadLost();

    // The on-screen controls, for drawing them and for tapping menu items
    const TouchControls& getTouch() const { return mTouch; }

private:
    bool usesKeys() const { return mDevice.kind == InputDevice::Kind::Any || mDevice.isKeyboard(); }
    bool usesTouch() const { return mDevice.kind == InputDevice::Kind::Any || mDevice.kind == InputDevice::Kind::Touch; }
    bool isSplitKeyboard() const { return mDevice.kind == InputDevice::Kind::KeyboardLeft || mDevice.kind == InputDevice::Kind::KeyboardRight; }
    bool anyKeyDown(const std::vector<int>& keys) const;
    bool anyKeyPressed(const std::vector<int>& keys) const;
    bool anyPadButtonDown(const std::vector<int>& buttons) const;
    int readDirection();
    void readMenu();
    ButtonMask readHeld() const;

    const engine::InputSystem& mSystem;
    Bindings mBindings;
    Bindings mLeftBindings = Bindings::leftKeyboard();
    Bindings mRightBindings = Bindings::rightKeyboard();
    InputDevice mDevice;
    int mGamepad = -1;
    bool mGamepadLost = false;

    int mFrameDirection = 5;
    ButtonMask mFrameHeld = 0;
    ButtonMask mFramePressed = 0;
    ButtonMask mPending = 0; // Pressed since the last step, even if already let go
    ButtonMask mTickHeld = 0;
    PadStyle mPadStyle = PadStyle::Xbox;
    int mStyledGamepad = -1; // The controller mPadStyle was worked out for
    MenuInput mMenu;
    int mMenuX = 0;
    int mMenuY = 0;
    float mMenuRepeat = 0.0f;
    bool mFrameFromStick = false;
    Vector2 mFrameStick{};
    bool mCurrentFromStick = false;
    Vector2 mCurrentStick{};

    InputFrame mCurrent;
    InputBuffer mBuffer;

    TouchControls mTouch;
    ButtonMask mTouchPressed = 0;
    ButtonMask mTouchHeld = 0;
    double mLastFightTime = -1.0;
};
