#pragma once

#include <string>

#include <array>
#include <vector>

#include <raylib.h>

#include <core/Trackable.h>

#include "SwitchProController.h"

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

        // The controller's USB vendor: 0x054C Sony, 0x057E Nintendo, 0x045E Microsoft. 0 when it can't be told,
        // as in the browser or for Xbox pads read through XInput.
        int getGamepadVendor(int gamepad) const;

        // GLFW's ID for the controller model, as used by SDL controller mappings; empty when unavailable
        std::string getGamepadGuid(int gamepad) const;

        // False for a controller with no known button layout: raylib then reads none of its buttons or sticks
        bool hasGamepadLayout(int gamepad) const;

        // The controller's own buttons, axes and hats, numbered as it reports them, before any layout is applied.
        // Empty in the browser.
        std::vector<bool> getRawButtons(int gamepad) const;
        std::vector<float> getRawAxes(int gamepad) const;
        std::vector<int> getRawHats(int gamepad) const; // Bit flags: 1 up, 2 right, 4 down, 8 left

        // A stick's position with a radial deadzone removed, rescaled so each axis still reaches -1 and 1. Down is +y.
        Vector2 getStick(int gamepad, bool rightStick, float deadzone) const;

        // Use these rather than raylib's own: a Switch Pro controller read directly is answered from that connection
        bool isGamepadButtonDown(int gamepad, int button) const;
        bool isGamepadButtonPressed(int gamepad, int button) const;

        // Whether this gamepad is a Switch Pro controller being read directly rather than through raylib
        bool isDirectSwitchPro(int gamepad) const;
        const SwitchProController& getSwitchPro() const { return mSwitchPro; }

        // How long the Switch Pro connection took during the last update, for profiling
        double getSwitchProSeconds() const { return mSwitchProSeconds; }

    private:
        void updateGamepads();

        std::vector<KeyboardKey> mHeldKeys;
        std::array<bool, MAX_PADS> mPadConnected{};
        SwitchProController mSwitchPro;
        SwitchProState mSwitchProBefore; // Last frame's state, for presses
        double mNow = 0.0;
        double mSwitchProSeconds = 0.0;
        bool mRespectImGui = true;
    };
}
