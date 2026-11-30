#pragma once

#include <array>
#include <string>
#include <vector>

#include "InputTypes.h"

// Which keys and controller buttons drive each game button and direction. Several can share one action.
struct Bindings
{
    enum Dir
    {
        LEFT,
        RIGHT,
        UP,
        DOWN,
        DIR_COUNT
    };

    std::array<std::vector<int>, BUTTON_COUNT> keys; // raylib KeyboardKey values
    std::array<std::vector<int>, BUTTON_COUNT> padButtons; // raylib GamepadButton values
    std::array<std::vector<int>, DIR_COUNT> directionKeys;
    bool useStick = true; // The d-pad always moves; the left stick does too unless this is off
    float stickDeadzone = 0.35f;

    static Bindings defaults();

    // Reads config/controls.yaml style settings. Returns false if the file can't be read; anything missing keeps its default.
    bool load(const std::string& path);
};

// Names as written in controls.yaml, case-insensitive: "U", "Space", "Left" for keys, "A", "RB", "Start" for buttons.
// Unknown names give 0 (KEY_NULL or GAMEPAD_BUTTON_UNKNOWN).
int keyFromName(const std::string& name);
int padButtonFromName(const std::string& name);

// "A, Left" becomes { KEY_A, KEY_LEFT }, skipping names that aren't recognised
std::vector<int> parseKeyList(const std::string& text);
std::vector<int> parsePadButtonList(const std::string& text);
