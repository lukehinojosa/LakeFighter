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

    // One keyboard shared by two players: the left player has WASD with R T Y over F G H, the right player the
    // arrows with the numpad's 4 5 6 over 1 2 3, or I O P over K L ; on a laptop
    static Bindings leftKeyboard();
    static Bindings rightKeyboard();

    // Reads config/controls.yaml style settings. Returns false if the file can't be read; anything missing keeps its default.
    bool load(const std::string& path);
};

// Names as written in controls.yaml, case-insensitive: "U", "Space", "Left" for keys, "A", "RB", "Start" for buttons.
// Unknown names give 0 (KEY_NULL or GAMEPAD_BUTTON_UNKNOWN).
int keyFromName(const std::string& name);
int padButtonFromName(const std::string& name);

// Which device's labels to show: Keyboard when no controller is in use
enum class PadStyle
{
    Keyboard,
    Xbox,
    PlayStation,
    Nintendo,
    Touch // The on-screen buttons of a phone or tablet
};

// Guessed from the name a controller reports, such as "PS5 Controller"; anything unrecognised gets Xbox labels
PadStyle padStyleFromName(const std::string& name);

// From the controller's USB vendor ID, which is more reliable than its name; falls back to the name's guess for
// vendors it doesn't know
PadStyle padStyleFromVendor(int vendor, const std::string& name);

// PlayStation face buttons are labelled with these codes, which the menus draw as the button's symbol
constexpr char PS_CROSS = '\x01';
constexpr char PS_CIRCLE = '\x02';
constexpr char PS_SQUARE = '\x03';
constexpr char PS_TRIANGLE = '\x04';

// Short labels for showing bindings on screen: "U", "Space" for keys; for buttons, the name printed on that
// position of the given controller, such as "X" on Xbox, Y on a Switch, or the square on PlayStation
std::string keyLabel(int key);
std::string padButtonLabel(int button, PadStyle style = PadStyle::Xbox);

// "A, Left" becomes { KEY_A, KEY_LEFT }, skipping names that aren't recognised
std::vector<int> parseKeyList(const std::string& text);
std::vector<int> parsePadButtonList(const std::string& text);
