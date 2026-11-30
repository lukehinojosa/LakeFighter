#include "PlayerInput.h"

#include <raylib.h>

#include "Direction.h"

void PlayerInput::beginFrame()
{
    if (mGamepad >= 0 && !mSystem.isGamepadConnected(mGamepad))
    {
        mGamepad = -1;
        mGamepadLost = true;
    }
    if (mGamepad < 0)
    {
        mGamepad = mSystem.getFirstGamepad();
    }

    ButtonMask held = readHeld();
    mFramePressed = held & ~mFrameHeld;
    mFrameHeld = held;
    mFrameDirection = readDirection();
    mPending |= mFramePressed;
}

void PlayerInput::sampleTick()
{
    ButtonMask held = mFrameHeld | mPending;
    mCurrent.direction = mFrameDirection;
    mCurrent.held = held;
    mCurrent.pressed = (held & ~mTickHeld) | mPending;
    mCurrent.released = mTickHeld & ~held;
    mTickHeld = held;
    mPending = 0;
    mBuffer.push(mCurrent);
}

void PlayerInput::resetTicks()
{
    mPending = 0;
    mTickHeld = mFrameHeld;
    mCurrent = InputFrame{ mFrameDirection, mFrameHeld, 0, 0 };
    mBuffer.clear();
}

bool PlayerInput::menuConfirmPressed() const
{
    if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE))
    {
        return true;
    }
    return mGamepad >= 0 && IsGamepadButtonPressed(mGamepad, GAMEPAD_BUTTON_MIDDLE_RIGHT);
}

bool PlayerInput::takeGamepadLost()
{
    bool lost = mGamepadLost;
    mGamepadLost = false;
    return lost;
}

bool PlayerInput::anyKeyDown(const std::vector<int>& keys) const
{
    for (int key : keys)
    {
        if (IsKeyDown(key))
        {
            return true;
        }
    }
    return false;
}

bool PlayerInput::anyPadButtonDown(const std::vector<int>& buttons) const
{
    if (mGamepad < 0)
    {
        return false;
    }
    for (int button : buttons)
    {
        if (IsGamepadButtonDown(mGamepad, button))
        {
            return true;
        }
    }
    return false;
}

int PlayerInput::readDirection() const
{
    bool left = anyKeyDown(mBindings.directionKeys[Bindings::LEFT]) || anyPadButtonDown({ GAMEPAD_BUTTON_LEFT_FACE_LEFT });
    bool right = anyKeyDown(mBindings.directionKeys[Bindings::RIGHT]) || anyPadButtonDown({ GAMEPAD_BUTTON_LEFT_FACE_RIGHT });
    bool up = anyKeyDown(mBindings.directionKeys[Bindings::UP]) || anyPadButtonDown({ GAMEPAD_BUTTON_LEFT_FACE_UP });
    bool down = anyKeyDown(mBindings.directionKeys[Bindings::DOWN]) || anyPadButtonDown({ GAMEPAD_BUTTON_LEFT_FACE_DOWN });

    int direction = directionFromDigital(left, right, up, down);
    if (direction == 5 && mBindings.useStick && mGamepad >= 0)
    {
        Vector2 stick = mSystem.getStick(mGamepad, false, mBindings.stickDeadzone);
        direction = directionFromStick(stick.x, stick.y);
    }
    return direction;
}

ButtonMask PlayerInput::readHeld() const
{
    ButtonMask held = 0;
    for (int button = 0; button < BUTTON_COUNT; ++button)
    {
        if (anyKeyDown(mBindings.keys[button]) || anyPadButtonDown(mBindings.padButtons[button]))
        {
            held |= maskOf(static_cast<Button>(button));
        }
    }
    return held;
}
