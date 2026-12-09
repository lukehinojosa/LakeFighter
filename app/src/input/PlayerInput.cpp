#include "PlayerInput.h"

#include <raylib.h>

#include "Direction.h"
#include "TouchSurface.h"

const Bindings& PlayerInput::getBindings() const
{
    if (mDevice.kind == InputDevice::Kind::KeyboardLeft)
    {
        return mLeftBindings;
    }
    if (mDevice.kind == InputDevice::Kind::KeyboardRight)
    {
        return mRightBindings;
    }
    return mBindings;
}

void PlayerInput::setDevice(InputDevice device)
{
    mDevice = device;
    mGamepad = -1;
    mGamepadLost = false;
    if (!usesTouch())
    {
        mTouch.hide();
    }
}

PadStyle PlayerInput::getPadStyle() const
{
    if (mTouch.isVisible() && usesTouch())
    {
        return PadStyle::Touch;
    }
    return mGamepad >= 0 ? mPadStyle : PadStyle::Keyboard;
}

void PlayerInput::beginFrame()
{
    if (mGamepad >= 0 && !mSystem.isGamepadConnected(mGamepad))
    {
        mGamepad = -1;
        mGamepadLost = true;
    }
    if (mDevice.kind == InputDevice::Kind::Gamepad)
    {
        if (mGamepad < 0 && mSystem.isGamepadConnected(mDevice.gamepad))
        {
            mGamepad = mDevice.gamepad;
        }
    }
    else if (mDevice.kind == InputDevice::Kind::Any)
    {
        if (mGamepad < 0)
        {
            mGamepad = mSystem.getFirstGamepad();
        }
    }
    else
    {
        mGamepad = -1;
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
    int direction = readDirection();
    if (held != 0 || direction != 5)
    {
        mTouch.hide();
    }
    bool fighting = mLastFightTime >= 0.0 && GetTime() - mLastFightTime < 0.1;
    static const std::vector<TouchPoint> kNoTouches;
    mTouch.update(usesTouch() ? getTouchPoints() : kNoTouches, (float)GetScreenWidth(), (float)GetScreenHeight(),
                  fighting ? TouchControls::Layout::Fight : TouchControls::Layout::Menu);
    ButtonMask touchHeld = mTouch.isVisible() ? mTouch.getHeld() : 0;
    mTouchPressed = touchHeld & ~mTouchHeld;
    mTouchHeld = touchHeld;
    if (direction == 5 && mTouch.isVisible())
    {
        direction = mTouch.getDirection();
    }
    held |= touchHeld;

    mFramePressed = held & ~mFrameHeld;
    mFrameHeld = held;
    mFrameDirection = direction;
    mPending |= mFramePressed;
    readMenu();
}

void PlayerInput::readMenu()
{
    bool pad = mGamepad >= 0;
    Vector2 stick = pad ? mSystem.getStick(mGamepad, false, 0.5f) : Vector2{};
    bool keys = usesKeys();
    bool split = isSplitKeyboard();
    const Bindings& bindings = getBindings();
    auto held = [&](int key, int alternate, Bindings::Dir dir, int padButton) {
        bool keyDown = split ? anyKeyDown(bindings.directionKeys[dir]) : keys && (IsKeyDown(key) || IsKeyDown(alternate));
        return keyDown || (pad && mSystem.isGamepadButtonDown(mGamepad, padButton));
    };
    int x = (held(KEY_RIGHT, KEY_D, Bindings::RIGHT, GAMEPAD_BUTTON_LEFT_FACE_RIGHT) || stick.x > 0.5f ? 1 : 0) -
            (held(KEY_LEFT, KEY_A, Bindings::LEFT, GAMEPAD_BUTTON_LEFT_FACE_LEFT) || stick.x < -0.5f ? 1 : 0);
    int y = (held(KEY_DOWN, KEY_S, Bindings::DOWN, GAMEPAD_BUTTON_LEFT_FACE_DOWN) || stick.y > 0.5f ? 1 : 0) -
            (held(KEY_UP, KEY_W, Bindings::UP, GAMEPAD_BUTTON_LEFT_FACE_UP) || stick.y < -0.5f ? 1 : 0);
    if (x == 0 && y == 0 && mTouch.isVisible())
    {
        x = directionX(mTouch.getDirection());
        y = -directionY(mTouch.getDirection());
    }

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
    bool wholeKeyboard = keys && !split;
    mMenu.confirm = (wholeKeyboard && (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER) || IsKeyPressed(KEY_SPACE))) ||
                    (pad && mSystem.isGamepadButtonPressed(mGamepad, confirmButton));
    mMenu.back = (wholeKeyboard && (IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_BACKSPACE))) || (pad && mSystem.isGamepadButtonPressed(mGamepad, backButton));
    if (split)
    {
        // A keyboard half confirms and goes back with its own foot keys, as a controller would
        mMenu.confirm = mMenu.confirm || anyKeyPressed(bindings.keys[(int)Button::LF]);
        mMenu.back = mMenu.back || anyKeyPressed(bindings.keys[(int)Button::MF]) || anyKeyPressed(bindings.keys[(int)Button::Start]);
    }
    if (mMenu.confirm || mMenu.back)
    {
        mTouch.hide();
    }

    // OK and Back are the foot buttons a controller confirms and goes back with
    mMenu.confirm = mMenu.confirm || (mTouchPressed & maskOf(Button::LF)) != 0;
    mMenu.back = mMenu.back || (mTouchPressed & maskOf(Button::MF)) != 0;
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
    if (isSplitKeyboard())
    {
        return anyKeyPressed(getBindings().keys[(int)Button::LF]) || anyKeyPressed(getBindings().keys[(int)Button::Start]);
    }
    if (usesKeys() && (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE)))
    {
        return true;
    }
    if ((mTouchPressed & (maskOf(Button::LF) | maskOf(Button::Start))) != 0)
    {
        return true;
    }
    return mGamepad >= 0 && mSystem.isGamepadButtonPressed(mGamepad, GAMEPAD_BUTTON_MIDDLE_RIGHT);
}

void PlayerInput::markFighting()
{
    mLastFightTime = GetTime();
}

bool PlayerInput::takeGamepadLost()
{
    bool lost = mGamepadLost;
    mGamepadLost = false;
    return lost;
}

bool PlayerInput::anyKeyPressed(const std::vector<int>& keys) const
{
    for (int key : keys)
    {
        if (IsKeyPressed(key))
        {
            return true;
        }
    }
    return false;
}

bool PlayerInput::anyKeyDown(const std::vector<int>& keys) const
{
    if (!usesKeys())
    {
        return false;
    }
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
    const Bindings& bindings = getBindings();
    bool left = anyKeyDown(bindings.directionKeys[Bindings::LEFT]) || anyPadButtonDown({ GAMEPAD_BUTTON_LEFT_FACE_LEFT });
    bool right = anyKeyDown(bindings.directionKeys[Bindings::RIGHT]) || anyPadButtonDown({ GAMEPAD_BUTTON_LEFT_FACE_RIGHT });
    bool up = anyKeyDown(bindings.directionKeys[Bindings::UP]) || anyPadButtonDown({ GAMEPAD_BUTTON_LEFT_FACE_UP });
    bool down = anyKeyDown(bindings.directionKeys[Bindings::DOWN]) || anyPadButtonDown({ GAMEPAD_BUTTON_LEFT_FACE_DOWN });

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
        if (anyKeyDown(getBindings().keys[button]) || anyPadButtonDown(mBindings.padButtons[button]))
        {
            held |= maskOf(static_cast<Button>(button));
        }
    }
    return held;
}
