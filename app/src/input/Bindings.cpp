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

std::vector<int> parseKeyList(const std::string& text)
{
    return parseList(text, keyFromName);
}

std::vector<int> parsePadButtonList(const std::string& text)
{
    return parseList(text, padButtonFromName);
}
