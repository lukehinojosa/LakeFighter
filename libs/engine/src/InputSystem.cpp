#include "engine/InputSystem.h"
#include "engine/InterfaceEvent.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

#ifdef ENGINE_HAS_GLFW
#define GLFW_INCLUDE_NONE // Only the joystick calls are needed, not OpenGL's headers
#include <GLFW/glfw3.h>
#endif

#include <imgui.h>

#include <core/EventSystem.h>

namespace engine
{
    namespace
    {
        // raylib names buttons by position, so the bottom face button is the Switch's B and the right one its A
        bool switchProButton(const SwitchProState& state, int button)
        {
            switch (button)
            {
            case GAMEPAD_BUTTON_LEFT_FACE_UP:
                return state.up;
            case GAMEPAD_BUTTON_LEFT_FACE_RIGHT:
                return state.right;
            case GAMEPAD_BUTTON_LEFT_FACE_DOWN:
                return state.down;
            case GAMEPAD_BUTTON_LEFT_FACE_LEFT:
                return state.left;
            case GAMEPAD_BUTTON_RIGHT_FACE_UP:
                return state.x;
            case GAMEPAD_BUTTON_RIGHT_FACE_RIGHT:
                return state.a;
            case GAMEPAD_BUTTON_RIGHT_FACE_DOWN:
                return state.b;
            case GAMEPAD_BUTTON_RIGHT_FACE_LEFT:
                return state.y;
            case GAMEPAD_BUTTON_LEFT_TRIGGER_1:
                return state.l;
            case GAMEPAD_BUTTON_LEFT_TRIGGER_2:
                return state.zl;
            case GAMEPAD_BUTTON_RIGHT_TRIGGER_1:
                return state.r;
            case GAMEPAD_BUTTON_RIGHT_TRIGGER_2:
                return state.zr;
            case GAMEPAD_BUTTON_MIDDLE_LEFT:
                return state.minus;
            case GAMEPAD_BUTTON_MIDDLE:
                return state.home;
            case GAMEPAD_BUTTON_MIDDLE_RIGHT:
                return state.plus;
            case GAMEPAD_BUTTON_LEFT_THUMB:
                return state.leftStick;
            case GAMEPAD_BUTTON_RIGHT_THUMB:
                return state.rightStick;
            default:
                return false;
            }
        }
    }

    void InputSystem::update()
    {
        core::EventSystem* pEventSystem = core::EventSystem::getInstance();
        if (pEventSystem == nullptr)
        {
            return;
        }

        mNow = GetTime();
        mSwitchProBefore = mSwitchPro.getState();
        bool nintendoConnected = false;
        for (int pad = 0; pad < MAX_PADS; ++pad)
        {
            nintendoConnected = nintendoConnected || (mPadConnected[pad] && getGamepadVendor(pad) == 0x057E);
        }
        mSwitchPro.update(mNow, nintendoConnected);
        mSwitchProSeconds = GetTime() - mNow;
        updateGamepads();

        bool imguiOwnsKeyboard = false;
        bool imguiOwnsMouse = false;
        if (mRespectImGui && ImGui::GetCurrentContext() != nullptr)
        {
            imguiOwnsKeyboard = ImGui::GetIO().WantCaptureKeyboard;
            imguiOwnsMouse = ImGui::GetIO().WantCaptureMouse;
        }

        // Releases first, so a key tapped within one frame still reports both
        for (auto it = mHeldKeys.begin(); it != mHeldKeys.end();)
        {
            if (IsKeyReleased(*it) || !IsKeyDown(*it))
            {
                pEventSystem->fireEvent(KeyboardEvent(*it, InputAction::RELEASED));
                it = mHeldKeys.erase(it);
            }
            else
            {
                ++it;
            }
        }

        for (int key = GetKeyPressed(); key != 0; key = GetKeyPressed())
        {
            if (imguiOwnsKeyboard)
            {
                continue;
            }

            KeyboardKey pressed = static_cast<KeyboardKey>(key);
            if (std::find(mHeldKeys.begin(), mHeldKeys.end(), pressed) == mHeldKeys.end())
            {
                mHeldKeys.push_back(pressed);
            }
            pEventSystem->fireEvent(KeyboardEvent(pressed, InputAction::PRESSED));
        }

        if (imguiOwnsMouse)
        {
            return;
        }

        const MouseButton buttons[] = { MOUSE_BUTTON_LEFT, MOUSE_BUTTON_RIGHT, MOUSE_BUTTON_MIDDLE };
        Vector2 position = GetMousePosition();
        for (MouseButton button : buttons)
        {
            if (IsMouseButtonPressed(button))
            {
                pEventSystem->fireEvent(MouseEvent(position, button, InputAction::PRESSED));
            }
            if (IsMouseButtonReleased(button))
            {
                pEventSystem->fireEvent(MouseEvent(position, button, InputAction::RELEASED));
            }
        }
    }

    void InputSystem::updateGamepads()
    {
        core::EventSystem* pEventSystem = core::EventSystem::getInstance();
        for (int pad = 0; pad < MAX_PADS; ++pad)
        {
            bool connected = IsGamepadAvailable(pad);
            if (connected != mPadConnected[pad])
            {
                mPadConnected[pad] = connected;
                pEventSystem->fireEvent(GamepadConnectionEvent(pad, connected));
            }
            if (!connected)
            {
                continue;
            }

            for (int button = GAMEPAD_BUTTON_LEFT_FACE_UP; button <= GAMEPAD_BUTTON_RIGHT_THUMB; ++button)
            {
                GamepadButton padButton = static_cast<GamepadButton>(button);
                if (isGamepadButtonPressed(pad, button))
                {
                    pEventSystem->fireEvent(GamepadButtonEvent(pad, padButton, InputAction::PRESSED));
                }
                bool released = isDirectSwitchPro(pad) ? (!isGamepadButtonDown(pad, button) && switchProButton(mSwitchProBefore, button))
                                                       : IsGamepadButtonReleased(pad, padButton);
                if (released)
                {
                    pEventSystem->fireEvent(GamepadButtonEvent(pad, padButton, InputAction::RELEASED));
                }
            }
        }
    }

    bool InputSystem::isGamepadConnected(int gamepad) const
    {
        return gamepad >= 0 && gamepad < MAX_PADS && mPadConnected[gamepad];
    }

    int InputSystem::getGamepadVendor(int gamepad) const
    {
#ifdef ENGINE_HAS_GLFW
        // raylib numbers gamepads the same way GLFW numbers joysticks.
        // SDL-style GUIDs hold the vendor in bytes 4 and 5, low byte first.
        const char* pGuid = glfwGetJoystickGUID(gamepad);
        unsigned int low = 0;
        unsigned int high = 0;
        if (pGuid == nullptr || std::strlen(pGuid) < 12 || std::sscanf(pGuid + 8, "%2x%2x", &low, &high) != 2)
        {
            return 0;
        }
        return (int)(low | (high << 8));
#else
        (void)gamepad;
        return 0;
#endif
    }

    std::string InputSystem::getGamepadGuid(int gamepad) const
    {
#ifdef ENGINE_HAS_GLFW
        const char* pGuid = glfwGetJoystickGUID(gamepad);
        return pGuid == nullptr ? std::string() : std::string(pGuid);
#else
        (void)gamepad;
        return std::string();
#endif
    }

    bool InputSystem::isDirectSwitchPro(int gamepad) const
    {
        if (!isGamepadConnected(gamepad) || !mSwitchPro.isLive(mNow) || getGamepadVendor(gamepad) != 0x057E)
        {
            return false;
        }
#ifdef ENGINE_HAS_GLFW
        // The product sits after the vendor in the ID, low byte first: 0920 is the Pro Controller's 2009
        const char* pGuid = glfwGetJoystickGUID(gamepad);
        return pGuid != nullptr && std::strlen(pGuid) >= 20 && std::strncmp(pGuid + 16, "0920", 4) == 0;
#else
        return false;
#endif
    }

    bool InputSystem::isGamepadButtonDown(int gamepad, int button) const
    {
        if (isDirectSwitchPro(gamepad))
        {
            return switchProButton(mSwitchPro.getState(), button);
        }
        return IsGamepadButtonDown(gamepad, button);
    }

    bool InputSystem::isGamepadButtonPressed(int gamepad, int button) const
    {
        if (isDirectSwitchPro(gamepad))
        {
            return switchProButton(mSwitchPro.getState(), button) && !switchProButton(mSwitchProBefore, button);
        }
        return IsGamepadButtonPressed(gamepad, button);
    }

    bool InputSystem::hasGamepadLayout(int gamepad) const
    {
        if (isDirectSwitchPro(gamepad))
        {
            return true;
        }
#ifdef ENGINE_HAS_GLFW
        return glfwJoystickIsGamepad(gamepad) == GLFW_TRUE;
#else
        return isGamepadConnected(gamepad);
#endif
    }

    std::vector<bool> InputSystem::getRawButtons(int gamepad) const
    {
        std::vector<bool> buttons;
#ifdef ENGINE_HAS_GLFW
        int count = 0;
        const unsigned char* pButtons = glfwGetJoystickButtons(gamepad, &count);
        for (int index = 0; pButtons != nullptr && index < count; ++index)
        {
            buttons.push_back(pButtons[index] == GLFW_PRESS);
        }
#else
        (void)gamepad;
#endif
        return buttons;
    }

    std::vector<float> InputSystem::getRawAxes(int gamepad) const
    {
        std::vector<float> axes;
#ifdef ENGINE_HAS_GLFW
        int count = 0;
        const float* pAxes = glfwGetJoystickAxes(gamepad, &count);
        for (int index = 0; pAxes != nullptr && index < count; ++index)
        {
            axes.push_back(pAxes[index]);
        }
#else
        (void)gamepad;
#endif
        return axes;
    }

    std::vector<int> InputSystem::getRawHats(int gamepad) const
    {
        std::vector<int> hats;
#ifdef ENGINE_HAS_GLFW
        int count = 0;
        const unsigned char* pHats = glfwGetJoystickHats(gamepad, &count);
        for (int index = 0; pHats != nullptr && index < count; ++index)
        {
            hats.push_back(pHats[index]);
        }
#else
        (void)gamepad;
#endif
        return hats;
    }

    int InputSystem::getFirstGamepad() const
    {
        for (int pad = 0; pad < MAX_PADS; ++pad)
        {
            if (mPadConnected[pad])
            {
                return pad;
            }
        }
        return -1;
    }

    Vector2 InputSystem::getStick(int gamepad, bool rightStick, float deadzone) const
    {
        if (!isGamepadConnected(gamepad))
        {
            return { 0.0f, 0.0f };
        }
        Vector2 stick{};
        if (isDirectSwitchPro(gamepad))
        {
            const SwitchProState& state = mSwitchPro.getState();
            stick = rightStick ? Vector2{ state.rightX, -state.rightY } : Vector2{ state.leftX, -state.leftY };
        }
        else
        {
            GamepadAxis axisX = rightStick ? GAMEPAD_AXIS_RIGHT_X : GAMEPAD_AXIS_LEFT_X;
            GamepadAxis axisY = rightStick ? GAMEPAD_AXIS_RIGHT_Y : GAMEPAD_AXIS_LEFT_Y;
            stick = Vector2{ GetGamepadAxisMovement(gamepad, axisX), GetGamepadAxisMovement(gamepad, axisY) };
        }

        float length = std::sqrt(stick.x * stick.x + stick.y * stick.y);
        if (length <= deadzone || deadzone >= 1.0f)
        {
            return { 0.0f, 0.0f };
        }
        float scaled = std::min((length - deadzone) / (1.0f - deadzone), 1.0f);
        return { stick.x / length * scaled, stick.y / length * scaled };
    }
}
