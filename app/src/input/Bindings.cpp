#include "Bindings.h"

#include <algorithm>
#include <cctype>
#include <map>

#include <raylib.h>

#ifdef TEMPLATE_HAS_CONFIG
#include <core/Config.h>
#endif

namespace
{
    // The names used for each button in controls.yaml, in Button order
    const char* const kButtonKeys[BUTTON_COUNT] = { "ls", "ms", "hs", "lf", "mf", "hf", "throw", "start" };
    const char* const kDirectionKeys[Bindings::DIR_COUNT] = { "left", "right", "up", "down" };

    std::string toLower(std::string text)
    {
        std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return (char)std::tolower(c); });
        return text;
    }

    std::string trim(const std::string& text)
    {
        std::size_t first = text.find_first_not_of(" \t");
        if (first == std::string::npos)
        {
            return "";
        }
        std::size_t last = text.find_last_not_of(" \t");
        return text.substr(first, last - first + 1);
    }

    template <typename Lookup>
    std::vector<int> parseList(const std::string& text, Lookup lookup)
    {
        std::vector<int> values;
        std::size_t start = 0;
        while (start <= text.size())
        {
            std::size_t comma = text.find(',', start);
            if (comma == std::string::npos)
            {
                comma = text.size();
            }
            int value = lookup(trim(text.substr(start, comma - start)));
            if (value != 0)
            {
                values.push_back(value);
            }
            start = comma + 1;
        }
        return values;
    }
}

Bindings Bindings::leftKeyboard()
{
    Bindings bindings;
    bindings.directionKeys[LEFT] = { KEY_A };
    bindings.directionKeys[RIGHT] = { KEY_D };
    bindings.directionKeys[UP] = { KEY_W };
    bindings.directionKeys[DOWN] = { KEY_S };
    bindings.keys[(int)Button::LS] = { KEY_R };
    bindings.keys[(int)Button::MS] = { KEY_T };
    bindings.keys[(int)Button::HS] = { KEY_Y };
    bindings.keys[(int)Button::LF] = { KEY_F };
    bindings.keys[(int)Button::MF] = { KEY_G };
    bindings.keys[(int)Button::HF] = { KEY_H };
    bindings.keys[(int)Button::Throw] = { KEY_V };
    bindings.keys[(int)Button::Start] = { KEY_ESCAPE, KEY_TAB };
    return bindings;
}

Bindings Bindings::rightKeyboard()
{
    Bindings bindings;
    bindings.directionKeys[LEFT] = { KEY_LEFT };
    bindings.directionKeys[RIGHT] = { KEY_RIGHT };
    bindings.directionKeys[UP] = { KEY_UP };
    bindings.directionKeys[DOWN] = { KEY_DOWN };
    bindings.keys[(int)Button::LS] = { KEY_KP_4, KEY_I };
    bindings.keys[(int)Button::MS] = { KEY_KP_5, KEY_O };
    bindings.keys[(int)Button::HS] = { KEY_KP_6, KEY_P };
    bindings.keys[(int)Button::LF] = { KEY_KP_1, KEY_K };
    bindings.keys[(int)Button::MF] = { KEY_KP_2, KEY_L };
    bindings.keys[(int)Button::HF] = { KEY_KP_3, KEY_SEMICOLON };
    bindings.keys[(int)Button::Throw] = { KEY_KP_0, KEY_RIGHT_SHIFT };
    bindings.keys[(int)Button::Start] = { KEY_ENTER, KEY_KP_ENTER, KEY_BACKSPACE };
    return bindings;
}

Bindings Bindings::defaults()
{
    Bindings bindings;
    bindings.directionKeys[LEFT] = { KEY_A, KEY_LEFT };
    bindings.directionKeys[RIGHT] = { KEY_D, KEY_RIGHT };
    bindings.directionKeys[UP] = { KEY_W, KEY_UP };
    bindings.directionKeys[DOWN] = { KEY_S, KEY_DOWN };

    auto set = [&bindings](Button button, std::vector<int> keys, std::vector<int> padButtons)
    {
        bindings.keys[(int)button] = std::move(keys);
        bindings.padButtons[(int)button] = std::move(padButtons);
    };
    set(Button::LS, { KEY_U }, { GAMEPAD_BUTTON_RIGHT_FACE_LEFT });
    set(Button::MS, { KEY_I }, { GAMEPAD_BUTTON_RIGHT_FACE_UP });
    set(Button::HS, { KEY_O }, { GAMEPAD_BUTTON_RIGHT_TRIGGER_1 });
    set(Button::LF, { KEY_J }, { GAMEPAD_BUTTON_RIGHT_FACE_DOWN });
    set(Button::MF, { KEY_K }, { GAMEPAD_BUTTON_RIGHT_FACE_RIGHT });
    set(Button::HF, { KEY_L }, { GAMEPAD_BUTTON_RIGHT_TRIGGER_2 });
    set(Button::Throw, { KEY_SPACE }, { GAMEPAD_BUTTON_LEFT_TRIGGER_1 });
    set(Button::Start, { KEY_ESCAPE, KEY_P }, { GAMEPAD_BUTTON_MIDDLE_RIGHT });
    return bindings;
}

bool Bindings::load(const std::string& path)
{
#ifdef TEMPLATE_HAS_CONFIG
    core::Config config;
    if (!config.load(path))
    {
        return false;
    }

    for (int dir = 0; dir < DIR_COUNT; ++dir)
    {
        std::string text = config.get<std::string>(std::string("keyboard.") + kDirectionKeys[dir], "");
        if (!text.empty())
        {
            directionKeys[dir] = parseKeyList(text);
        }
    }
    for (int button = 0; button < BUTTON_COUNT; ++button)
    {
        std::string keyText = config.get<std::string>(std::string("keyboard.") + kButtonKeys[button], "");
        if (!keyText.empty())
        {
            keys[button] = parseKeyList(keyText);
        }
        std::string padText = config.get<std::string>(std::string("gamepad.") + kButtonKeys[button], "");
        if (!padText.empty())
        {
            padButtons[button] = parsePadButtonList(padText);
        }
    }
    useStick = config.get("gamepad.use_stick", useStick);
    stickDeadzone = std::clamp(config.get("gamepad.stick_deadzone", stickDeadzone), 0.0f, 0.95f);
    return true;
#else
    (void)path;
    return false;
#endif
}

int keyFromName(const std::string& name)
{
    std::string lower = toLower(trim(name));
    if (lower.size() == 1)
    {
        char c = lower[0];
        if (c >= 'a' && c <= 'z')
        {
            return KEY_A + (c - 'a');
        }
        if (c >= '0' && c <= '9')
        {
            return KEY_ZERO + (c - '0');
        }
    }

    static const std::map<std::string, int> named = {
        { "space", KEY_SPACE },       { "enter", KEY_ENTER },         { "escape", KEY_ESCAPE },     { "tab", KEY_TAB },
        { "backspace", KEY_BACKSPACE }, { "left", KEY_LEFT },         { "right", KEY_RIGHT },       { "up", KEY_UP },
        { "down", KEY_DOWN },         { "leftshift", KEY_LEFT_SHIFT }, { "rightshift", KEY_RIGHT_SHIFT },
        { "leftctrl", KEY_LEFT_CONTROL }, { "rightctrl", KEY_RIGHT_CONTROL }, { "leftalt", KEY_LEFT_ALT },
        { "rightalt", KEY_RIGHT_ALT }, { "semicolon", KEY_SEMICOLON }, { "comma", KEY_COMMA },     { "period", KEY_PERIOD },
        { "slash", KEY_SLASH },       { "apostrophe", KEY_APOSTROPHE }, { "leftbracket", KEY_LEFT_BRACKET },
        { "rightbracket", KEY_RIGHT_BRACKET },
    };
    auto it = named.find(lower);
    return it == named.end() ? KEY_NULL : it->second;
}

int padButtonFromName(const std::string& name)
{
    // Xbox names, with PlayStation names for the same positions
    static const std::map<std::string, int> named = {
        { "a", GAMEPAD_BUTTON_RIGHT_FACE_DOWN },      { "cross", GAMEPAD_BUTTON_RIGHT_FACE_DOWN },
        { "b", GAMEPAD_BUTTON_RIGHT_FACE_RIGHT },     { "circle", GAMEPAD_BUTTON_RIGHT_FACE_RIGHT },
        { "x", GAMEPAD_BUTTON_RIGHT_FACE_LEFT },      { "square", GAMEPAD_BUTTON_RIGHT_FACE_LEFT },
        { "y", GAMEPAD_BUTTON_RIGHT_FACE_UP },        { "triangle", GAMEPAD_BUTTON_RIGHT_FACE_UP },
        { "lb", GAMEPAD_BUTTON_LEFT_TRIGGER_1 },      { "l1", GAMEPAD_BUTTON_LEFT_TRIGGER_1 },
        { "rb", GAMEPAD_BUTTON_RIGHT_TRIGGER_1 },     { "r1", GAMEPAD_BUTTON_RIGHT_TRIGGER_1 },
        { "lt", GAMEPAD_BUTTON_LEFT_TRIGGER_2 },      { "l2", GAMEPAD_BUTTON_LEFT_TRIGGER_2 },
        { "rt", GAMEPAD_BUTTON_RIGHT_TRIGGER_2 },     { "r2", GAMEPAD_BUTTON_RIGHT_TRIGGER_2 },
        { "back", GAMEPAD_BUTTON_MIDDLE_LEFT },       { "select", GAMEPAD_BUTTON_MIDDLE_LEFT },
        { "start", GAMEPAD_BUTTON_MIDDLE_RIGHT },     { "guide", GAMEPAD_BUTTON_MIDDLE },
        { "l3", GAMEPAD_BUTTON_LEFT_THUMB },          { "r3", GAMEPAD_BUTTON_RIGHT_THUMB },
        { "dpadup", GAMEPAD_BUTTON_LEFT_FACE_UP },    { "dpaddown", GAMEPAD_BUTTON_LEFT_FACE_DOWN },
        { "dpadleft", GAMEPAD_BUTTON_LEFT_FACE_LEFT }, { "dpadright", GAMEPAD_BUTTON_LEFT_FACE_RIGHT },
    };
    auto it = named.find(toLower(trim(name)));
    return it == named.end() ? GAMEPAD_BUTTON_UNKNOWN : it->second;
}

std::string keyLabel(int key)
{
    if (key >= KEY_A && key <= KEY_Z)
    {
        return std::string(1, (char)('A' + (key - KEY_A)));
    }
    if (key >= KEY_ZERO && key <= KEY_NINE)
    {
        return std::string(1, (char)('0' + (key - KEY_ZERO)));
    }
    switch (key)
    {
    case KEY_SPACE:
        return "Space";
    case KEY_ENTER:
        return "Enter";
    case KEY_ESCAPE:
        return "Esc";
    case KEY_TAB:
        return "Tab";
    case KEY_BACKSPACE:
        return "Backspace";
    case KEY_LEFT_SHIFT:
    case KEY_RIGHT_SHIFT:
        return "Shift";
    case KEY_LEFT_CONTROL:
    case KEY_RIGHT_CONTROL:
        return "Ctrl";
    case KEY_LEFT_ALT:
    case KEY_RIGHT_ALT:
        return "Alt";
    case KEY_SEMICOLON:
        return ";";
    case KEY_COMMA:
        return ",";
    case KEY_PERIOD:
        return ".";
    case KEY_SLASH:
        return "/";
    default:
        return "?";
    }
}

PadStyle padStyleFromName(const std::string& name)
{
    std::string lower = toLower(name);
    auto has = [&lower](const char* part) { return lower.find(part) != std::string::npos; };
    // Browsers often put the vendor ID in the name. A DualShock 4 calls itself plain "Wireless Controller".
    bool playStation = has("playstation") || has("ps3") || has("ps4") || has("ps5") || has("dualshock") || has("dualsense") ||
                       has("sony") || has("054c") || (has("wireless controller") && !has("xbox"));
    if (playStation)
    {
        return PadStyle::PlayStation;
    }
    if (has("nintendo") || has("switch") || has("pro controller") || has("joy-con") || has("joycon") || has("057e"))
    {
        return PadStyle::Nintendo;
    }
    return PadStyle::Xbox;
}

PadStyle padStyleFromVendor(int vendor, const std::string& name)
{
    switch (vendor)
    {
    case 0x054C:
        return PadStyle::PlayStation;
    case 0x057E:
        return PadStyle::Nintendo;
    case 0x045E:
        return PadStyle::Xbox;
    default:
        return padStyleFromName(name);
    }
}

std::string padButtonLabel(int button, PadStyle style)
{
    // Buttons are read by position, so the same position carries each maker's own name for it
    if (style == PadStyle::PlayStation)
    {
        switch (button)
        {
        case GAMEPAD_BUTTON_RIGHT_FACE_DOWN:
            return std::string(1, PS_CROSS);
        case GAMEPAD_BUTTON_RIGHT_FACE_RIGHT:
            return std::string(1, PS_CIRCLE);
        case GAMEPAD_BUTTON_RIGHT_FACE_LEFT:
            return std::string(1, PS_SQUARE);
        case GAMEPAD_BUTTON_RIGHT_FACE_UP:
            return std::string(1, PS_TRIANGLE);
        case GAMEPAD_BUTTON_LEFT_TRIGGER_1:
            return "L1";
        case GAMEPAD_BUTTON_RIGHT_TRIGGER_1:
            return "R1";
        case GAMEPAD_BUTTON_LEFT_TRIGGER_2:
            return "L2";
        case GAMEPAD_BUTTON_RIGHT_TRIGGER_2:
            return "R2";
        case GAMEPAD_BUTTON_MIDDLE_LEFT:
            return "Share";
        case GAMEPAD_BUTTON_MIDDLE_RIGHT:
            return "Options";
        default:
            break;
        }
    }
    else if (style == PadStyle::Nintendo)
    {
        switch (button)
        {
        case GAMEPAD_BUTTON_RIGHT_FACE_DOWN:
            return "B";
        case GAMEPAD_BUTTON_RIGHT_FACE_RIGHT:
            return "A";
        case GAMEPAD_BUTTON_RIGHT_FACE_LEFT:
            return "Y";
        case GAMEPAD_BUTTON_RIGHT_FACE_UP:
            return "X";
        case GAMEPAD_BUTTON_LEFT_TRIGGER_1:
            return "L";
        case GAMEPAD_BUTTON_RIGHT_TRIGGER_1:
            return "R";
        case GAMEPAD_BUTTON_LEFT_TRIGGER_2:
            return "ZL";
        case GAMEPAD_BUTTON_RIGHT_TRIGGER_2:
            return "ZR";
        case GAMEPAD_BUTTON_MIDDLE_LEFT:
            return "Minus";
        case GAMEPAD_BUTTON_MIDDLE_RIGHT:
            return "Plus";
        default:
            break;
        }
    }

    switch (button)
    {
    case GAMEPAD_BUTTON_RIGHT_FACE_DOWN:
        return "A";
    case GAMEPAD_BUTTON_RIGHT_FACE_RIGHT:
        return "B";
    case GAMEPAD_BUTTON_RIGHT_FACE_LEFT:
        return "X";
    case GAMEPAD_BUTTON_RIGHT_FACE_UP:
        return "Y";
    case GAMEPAD_BUTTON_LEFT_TRIGGER_1:
        return "LB";
    case GAMEPAD_BUTTON_RIGHT_TRIGGER_1:
        return "RB";
    case GAMEPAD_BUTTON_LEFT_TRIGGER_2:
        return "LT";
    case GAMEPAD_BUTTON_RIGHT_TRIGGER_2:
        return "RT";
    case GAMEPAD_BUTTON_MIDDLE_LEFT:
        return "Back";
    case GAMEPAD_BUTTON_MIDDLE_RIGHT:
        return "Start";
    case GAMEPAD_BUTTON_LEFT_THUMB:
        return "L3";
    case GAMEPAD_BUTTON_RIGHT_THUMB:
        return "R3";
    default:
        return "?";
    }
}

std::vector<int> parseKeyList(const std::string& text)
{
    return parseList(text, keyFromName);
}

std::vector<int> parsePadButtonList(const std::string& text)
{
    return parseList(text, padButtonFromName);
}
