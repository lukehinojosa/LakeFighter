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
    if (mGamepad != mStyledGamepad)
    {
        mStyledGamepad = mGamepad;
        mPadStyle = mGamepad >= 0 ? padStyleFromVendor(mSystem.getGamepadVendor(mGamepad), GetGamepadName(mGamepad)) : PadStyle::Xbox;
        if (mGamepad >= 0)
        {
            TraceLog(LOG_INFO, "CONTROLLER: %d '%s' guid %s, layout %s, raw %d buttons %d axes %d hats", mGamepad, GetGamepadName(mGamepad),
                     mSystem.getGamepadGuid(mGamepad).c_str(), mSystem.hasGamepadLayout(mGamepad) ? "known" : "missing",
                     (int)mSystem.getRawButtons(mGamepad).size(), (int)mSystem.getRawAxes(mGamepad).size(), (int)mSystem.getRawHats(mGamepad).size());
        }
    }

    ButtonMask held = readHeld();
    mFramePressed = held & ~mFrameHeld;
    mFrameHeld = held;
    mFrameDirection = readDirection();
    mPending |= mFramePressed;
    readMenu();
}

void PlayerInput::readMenu()
{
    bool pad = mGamepad >= 0;
    Vector2 stick = pad ? mSystem.getStick(mGamepad, false, 0.5f) : Vector2{};
    auto held = [&](int key, int alternate, int padButton) {
        return IsKeyDown(key) || IsKeyDown(alternate) || (pad && mSystem.isGamepadButtonDown(mGamepad, padButton));
    };
    int x = (held(KEY_RIGHT, KEY_D, GAMEPAD_BUTTON_LEFT_FACE_RIGHT) || stick.x > 0.5f ? 1 : 0) -
            (held(KEY_LEFT, KEY_A, GAMEPAD_BUTTON_LEFT_FACE_LEFT) || stick.x < -0.5f ? 1 : 0);
    int y = (held(KEY_DOWN, KEY_S, GAMEPAD_BUTTON_LEFT_FACE_DOWN) || stick.y > 0.5f ? 1 : 0) -
            (held(KEY_UP, KEY_W, GAMEPAD_BUTTON_LEFT_FACE_UP) || stick.y < -0.5f ? 1 : 0);

    // A new direction steps at once; holding it repeats after a short pause
    bool step = false;
    if (x != mMenuX || y != mMenuY)
    {
        step = x != 0 || y != 0;
        mMenuRepeat = 0.35f;
    }
    else if (x != 0 || y != 0)
    {
        mMenuRepeat -= GetFrameTime();
        if (mMenuRepeat <= 0.0f)
        {
            step = true;
            mMenuRepeat = 0.09f;
        }
    }
    mMenuX = x;
    mMenuY = y;

    mMenu = MenuInput{};
    if (step)
    {
        mMenu.up = y < 0;
        mMenu.down = y > 0;
        mMenu.left = x < 0;
        mMenu.right = x > 0;
    }
    // Nintendo controllers select with the right button and go back with the bottom one
    bool nintendo = mPadStyle == PadStyle::Nintendo;
    int confirmButton = nintendo ? GAMEPAD_BUTTON_RIGHT_FACE_RIGHT : GAMEPAD_BUTTON_RIGHT_FACE_DOWN;
    int backButton = nintendo ? GAMEPAD_BUTTON_RIGHT_FACE_DOWN : GAMEPAD_BUTTON_RIGHT_FACE_RIGHT;
    mMenu.confirm = IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER) || IsKeyPressed(KEY_SPACE) || (pad && mSystem.isGamepadButtonPressed(mGamepad, confirmButton));
    mMenu.back = IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_BACKSPACE) || (pad && mSystem.isGamepadButtonPressed(mGamepad, backButton));
}

void PlayerInput::sampleTick()
{
    ButtonMask held = mFrameHeld | mPending;
    mCurrent.direction = mFrameDirection;
    mCurrentFromStick = mFrameFromStick;
    mCurrentStick = mFrameStick;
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
    return mGamepad >= 0 && mSystem.isGamepadButtonPressed(mGamepad, GAMEPAD_BUTTON_MIDDLE_RIGHT);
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
        if (mSystem.isGamepadButtonDown(mGamepad, button))
        {
            return true;
        }
    }
    return false;
}

int PlayerInput::readDirection()
{
    bool left = anyKeyDown(mBindings.directionKeys[Bindings::LEFT]) || anyPadButtonDown({ GAMEPAD_BUTTON_LEFT_FACE_LEFT });
    bool right = anyKeyDown(mBindings.directionKeys[Bindings::RIGHT]) || anyPadButtonDown({ GAMEPAD_BUTTON_LEFT_FACE_RIGHT });
    bool up = anyKeyDown(mBindings.directionKeys[Bindings::UP]) || anyPadButtonDown({ GAMEPAD_BUTTON_LEFT_FACE_UP });
    bool down = anyKeyDown(mBindings.directionKeys[Bindings::DOWN]) || anyPadButtonDown({ GAMEPAD_BUTTON_LEFT_FACE_DOWN });

    int direction = directionFromDigital(left, right, up, down);
    mFrameFromStick = false;
    mFrameStick = Vector2{};
    if (direction == 5 && mBindings.useStick && mGamepad >= 0)
    {
        mFrameStick = mSystem.getStick(mGamepad, false, mBindings.stickDeadzone);
        direction = directionFromStick(mFrameStick.x, mFrameStick.y);
        mFrameFromStick = direction != 5;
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
