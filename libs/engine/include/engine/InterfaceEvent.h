#pragma once

#include <raylib.h>

#include <core/Event.h>

namespace engine
{
    // Game event enums should start at NUM_INTERFACE_EVENT_TYPES
    enum InterfaceEventType : core::EventType
    {
        KEYBOARD_EVENT = core::NUM_BASE_EVENT_TYPES,
        MOUSE_EVENT,
        GAMEPAD_BUTTON_EVENT,
        GAMEPAD_CONNECTION_EVENT,
        NUM_INTERFACE_EVENT_TYPES
    };

    enum class InputAction
    {
        PRESSED,
        RELEASED
    };

    class KeyboardEvent : public core::Event
    {
    public:
        KeyboardEvent(KeyboardKey key, InputAction action) : Event(KEYBOARD_EVENT), mKey(key), mAction(action) {}

        KeyboardKey getKey() const { return mKey; }
        InputAction getAction() const { return mAction; }

    private:
        KeyboardKey mKey;
        InputAction mAction;
    };

    class MouseEvent : public core::Event
    {
    public:
        MouseEvent(Vector2 position, MouseButton button, InputAction action)
            : Event(MOUSE_EVENT), mPosition(position), mButton(button), mAction(action)
        {
        }

        Vector2 getPosition() const { return mPosition; }
        MouseButton getButton() const { return mButton; }
        InputAction getAction() const { return mAction; }

    private:
        Vector2 mPosition;
        MouseButton mButton;
        InputAction mAction;
    };

    class GamepadButtonEvent : public core::Event
    {
    public:
        GamepadButtonEvent(int gamepad, GamepadButton button, InputAction action)
            : Event(GAMEPAD_BUTTON_EVENT), mGamepad(gamepad), mButton(button), mAction(action)
        {
        }

        int getGamepad() const { return mGamepad; }
        GamepadButton getButton() const { return mButton; }
        InputAction getAction() const { return mAction; }

    private:
        int mGamepad;
        GamepadButton mButton;
        InputAction mAction;
    };

    // Fired when a gamepad is plugged in or removed while the game runs, and for pads already present at startup
    class GamepadConnectionEvent : public core::Event
    {
    public:
        GamepadConnectionEvent(int gamepad, bool connected) : Event(GAMEPAD_CONNECTION_EVENT), mGamepad(gamepad), mConnected(connected) {}

        int getGamepad() const { return mGamepad; }
        bool isConnected() const { return mConnected; }

    private:
        int mGamepad;
        bool mConnected;
    };
}
