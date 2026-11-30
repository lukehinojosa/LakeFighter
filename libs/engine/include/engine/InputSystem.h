#pragma once

#include <array>
#include <vector>

#include <raylib.h>

#include <core/Trackable.h>

namespace engine
{
    // Polls raylib once per frame and fires keyboard, mouse and gamepad events through the EventSystem
    class InputSystem : public core::Trackable
    {
    public:
        static constexpr int MAX_PADS = 4;

        void update();

        // Input ImGui is using (typing in a text box, clicking a window) is not turned into events
        void setRespectImGui(bool respect) { mRespectImGui = respect; }

        bool isGamepadConnected(int gamepad) const;

        // The lowest numbered connected gamepad, or -1 when none is plugged in
        int getFirstGamepad() const;

        // A stick's position with a radial deadzone removed, rescaled so each axis still reaches -1 and 1. Down is +y.
        Vector2 getStick(int gamepad, bool rightStick, float deadzone) const;

    private:
        void updateGamepads();

        std::vector<KeyboardKey> mHeldKeys;
        std::array<bool, MAX_PADS> mPadConnected{};
        bool mRespectImGui = true;
    };
}
