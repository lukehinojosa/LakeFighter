#pragma once

// What a player is playing with. Any reads the keyboard, the first controller and the touch screen together, as
// when one person plays; the rest keep two players' controls apart.
struct InputDevice
{
    enum class Kind
    {
        Any,
        Keyboard,
        KeyboardLeft, // One half of a keyboard shared by two players
        KeyboardRight,
        Gamepad,
        Touch
    };

    Kind kind = Kind::Any;
    int gamepad = -1; // Which controller, for Gamepad

    bool operator==(const InputDevice& other) const { return kind == other.kind && gamepad == other.gamepad; }
    bool operator!=(const InputDevice& other) const { return !(*this == other); }
    bool isKeyboard() const { return kind == Kind::Keyboard || kind == Kind::KeyboardLeft || kind == Kind::KeyboardRight; }
};
