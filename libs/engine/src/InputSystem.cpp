#include "engine/InputSystem.h"
#include "engine/InterfaceEvent.h"

#include <algorithm>
#include <cmath>

#include <imgui.h>

#include <core/EventSystem.h>

namespace engine
{
    void InputSystem::update()
    {
        core::EventSystem* pEventSystem = core::EventSystem::getInstance();
        if (pEventSystem == nullptr)
        {
            return;
        }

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
                if (IsGamepadButtonPressed(pad, padButton))
                {
                    pEventSystem->fireEvent(GamepadButtonEvent(pad, padButton, InputAction::PRESSED));
                }
                if (IsGamepadButtonReleased(pad, padButton))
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
        GamepadAxis axisX = rightStick ? GAMEPAD_AXIS_RIGHT_X : GAMEPAD_AXIS_LEFT_X;
        GamepadAxis axisY = rightStick ? GAMEPAD_AXIS_RIGHT_Y : GAMEPAD_AXIS_LEFT_Y;
        Vector2 stick{ GetGamepadAxisMovement(gamepad, axisX), GetGamepadAxisMovement(gamepad, axisY) };

        float length = std::sqrt(stick.x * stick.x + stick.y * stick.y);
        if (length <= deadzone || deadzone >= 1.0f)
        {
            return { 0.0f, 0.0f };
        }
        float scaled = std::min((length - deadzone) / (1.0f - deadzone), 1.0f);
        return { stick.x / length * scaled, stick.y / length * scaled };
    }
}
