#pragma once

#include <cstdint>

// The game's buttons, independent of which key or controller button is bound to them
enum class Button : int
{
    LS, // Light shell
    MS,
    HS,
    LF, // Light foot
    MF,
    HF,
    Throw,
    Start,
    Count
};

constexpr int BUTTON_COUNT = static_cast<int>(Button::Count);

using ButtonMask = std::uint16_t;

constexpr ButtonMask maskOf(Button button)
{
    return static_cast<ButtonMask>(1u << static_cast<int>(button));
}

// Short label for displays, such as "LS" or "Start"
const char* buttonLabel(Button button);

// Everything the player is doing on one fixed step. Directions use numpad notation: 5 is neutral, 6 is right, 8 is up.
struct InputFrame
{
    int direction = 5;
    ButtonMask held = 0;
    ButtonMask pressed = 0;
    ButtonMask released = 0;

    bool isHeld(Button button) const { return (held & maskOf(button)) != 0; }
    bool wasPressed(Button button) const { return (pressed & maskOf(button)) != 0; }
    bool wasReleased(Button button) const { return (released & maskOf(button)) != 0; }
};
