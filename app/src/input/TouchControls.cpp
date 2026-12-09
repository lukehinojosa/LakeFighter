#include "TouchControls.h"

#include <algorithm>
#include <cmath>

#include "Direction.h"

namespace
{
    const float kStickSize = 0.17f; // Of the screen's shorter side
    const float kPadSize = 0.08f;
    const float kDeadZone = 0.3f; // Of the stick's radius
    const float kWander = 0.04f; // Of the shorter side, before a touch stops counting as a tap
    const float kReach = 1.3f; // How far past a button's edge a touch still presses it
}

void TouchControls::arrange(float width, float height)
{
    mWidth = width;
    mHeight = height;
    mUnit = std::min(width, height);
    float shrink = height > width ? 0.88f : 1.0f; // Held upright, the stick and buttons share the width
    float margin = mUnit * 0.05f;
    mStickRadius = mUnit * kStickSize * shrink;
    mRestX = margin + mStickRadius * 1.15f;
    mRestY = height - margin - mStickRadius * 1.15f;

    float radius = mUnit * kPadSize * shrink;
    float gap = radius * 2.5f;
    float notch = width > height ? gap * 0.5f : 0.0f; // Held sideways, a phone's notch can sit over the right edge
    float right = width - margin - notch - radius * 1.1f;
    float bottom = height - margin - radius * 1.1f;
    std::vector<Pad> pads;
    if (mLayout == Layout::Fight)
    {
        // Shell attacks along the top, foot attacks beneath, like an arcade panel
        pads.push_back(Pad{ right - 2 * gap, bottom - gap, radius, Button::LS, "LS" });
        pads.push_back(Pad{ right - gap, bottom - gap, radius, Button::MS, "MS" });
        pads.push_back(Pad{ right, bottom - gap, radius, Button::HS, "HS" });
        pads.push_back(Pad{ right - 2 * gap, bottom, radius, Button::LF, "LF" });
        pads.push_back(Pad{ right - gap, bottom, radius, Button::MF, "MF" });
        pads.push_back(Pad{ right, bottom, radius, Button::HF, "HF" });
        pads.push_back(Pad{ right, bottom - gap * 1.9f, radius * 0.7f, Button::Throw, "Throw" });
        pads.push_back(Pad{ width - margin - notch - radius * 0.7f, margin + radius * 0.7f, radius * 0.6f, Button::Start, "II" });
    }
    else
    {
        // OK and Back where a controller's confirm and back buttons are, so the same thumb finds them
        pads.push_back(Pad{ right, bottom - gap * 0.4f, radius * 1.1f, Button::LF, "OK" });
        pads.push_back(Pad{ right - gap * 1.2f, bottom, radius * 0.9f, Button::MF, "Back" });
    }
    mPads = pads;
}

bool TouchControls::startsStick(float x, float y) const
{
    if (mLayout == Layout::Fight)
    {
        return x < mWidth * 0.45f && y > mHeight * 0.2f;
    }
    // Menu items can sit anywhere, so only a touch near the d-pad steers
    return std::hypot(x - mRestX, y - mRestY) < mStickRadius * 1.5f;
}

int TouchControls::padAt(float x, float y) const
{
    int best = -1;
    float bestDistance = 0.0f;
    for (int index = 0; index < (int)mPads.size(); ++index)
    {
        const Pad& pad = mPads[index];
        float distance = std::hypot(x - pad.x, y - pad.y);
        if (distance < pad.radius * kReach && (best < 0 || distance < bestDistance))
        {
            best = index;
            bestDistance = distance;
        }
    }
    return best;
}

void TouchControls::update(const std::vector<TouchPoint>& touches, float width, float height, Layout layout)
{
    if (!touches.empty())
    {
        mVisible = true;
    }
    if (layout != mLayout || width != mWidth || height != mHeight || mPads.empty())
    {
        mLayout = layout;
        arrange(width, height);
    }
    mTapped = false;
    mDragY = 0.0f;

    // Fingers that lifted: a quick one that stayed put is a tap
    for (auto finger = mFingers.begin(); finger != mFingers.end();)
    {
        bool down = std::any_of(touches.begin(), touches.end(), [&](const TouchPoint& touch) { return touch.id == finger->id; });
        if (down)
        {
            ++finger;
            continue;
        }
        if (!finger->onControl && !finger->wandered && finger->frames < TAP_FRAMES)
        {
            mTapped = true;
            mTapX = finger->startX;
            mTapY = finger->startY;
        }
        if (finger->id == mStickId)
        {
            mStickId = -1;
        }
        finger = mFingers.erase(finger);
    }

    mHeld = 0;
    for (Pad& pad : mPads)
    {
        pad.held = false;
    }
    const TouchPoint* pStick = nullptr;
    for (const TouchPoint& touch : touches)
    {
        auto finger = std::find_if(mFingers.begin(), mFingers.end(), [&](const Finger& known) { return known.id == touch.id; });
        if (finger == mFingers.end())
        {
            Finger fresh{ touch.id, touch.x, touch.y, touch.y };
            if (padAt(touch.x, touch.y) >= 0)
            {
                fresh.onControl = true;
            }
            else if (mStickId < 0 && startsStick(touch.x, touch.y))
            {
                fresh.onControl = true;
                mStickId = touch.id;
                mStickX = mLayout == Layout::Fight ? touch.x : mRestX; // The fight stick appears under the thumb
                mStickY = mLayout == Layout::Fight ? touch.y : mRestY;
            }
            mFingers.push_back(fresh);
            finger = mFingers.end() - 1;
        }
        ++finger->frames;
        if (std::hypot(touch.x - finger->startX, touch.y - finger->startY) > mUnit * kWander)
        {
            finger->wandered = true;
        }

        if (touch.id == mStickId)
        {
            pStick = &touch;
            continue;
        }
        if (!finger->onControl)
        {
            if (finger->wandered)
            {
                if (mDragY == 0.0f)
                {
                    mDragY = touch.y - finger->lastY; // One finger drags at a time, from where it was put down
                }
                finger->lastY = touch.y;
            }
            continue;
        }
        int pad = padAt(touch.x, touch.y); // Sliding a thumb from one button onto the next presses the next
        if (pad >= 0)
        {
            mPads[pad].held = true;
            mHeld |= maskOf(mPads[pad].button);
        }
    }

    mDirection = 5;
    if (pStick == nullptr)
    {
        mStickX = mRestX;
        mStickY = mRestY;
        mKnobX = mRestX;
        mKnobY = mRestY;
        return;
    }
    float dx = pStick->x - mStickX;
    float dy = pStick->y - mStickY;
    float distance = std::hypot(dx, dy);
    if (distance > mStickRadius && mLayout == Layout::Fight)
    {
        // Dragging past the rim pulls the base along, so turning back the other way is quick
        float pull = (distance - mStickRadius) / distance;
        mStickX += dx * pull;
        mStickY += dy * pull;
        dx -= dx * pull;
        dy -= dy * pull;
        distance = mStickRadius;
    }
    float shown = std::min(1.0f, mStickRadius / std::max(distance, 0.001f));
    mKnobX = mStickX + dx * shown;
    mKnobY = mStickY + dy * shown;
    if (distance > mStickRadius * kDeadZone)
    {
        mDirection = directionFromStick(dx, dy);
    }
}
