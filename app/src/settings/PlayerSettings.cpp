#include "PlayerSettings.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <sstream>

#include <raylib.h>

#ifdef __EMSCRIPTEN__
#include <emscripten/emscripten.h>

EM_JS(char*, jsLoadSettings, (), {
    let text = "";
    try
    {
        text = window.localStorage.getItem("lakefighter.settings") || "";
    }
    catch (e)
    {
    }
    return stringToNewUTF8(text);
});

EM_JS(void, jsSaveSettings, (const char* text), {
    try
    {
        window.localStorage.setItem("lakefighter.settings", UTF8ToString(text));
    }
    catch (e)
    {
    }
});
#endif

namespace
{
    std::string trim(const std::string& text)
    {
        std::size_t first = text.find_first_not_of(" \t\r");
        std::size_t last = text.find_last_not_of(" \t\r");
        return first == std::string::npos ? "" : text.substr(first, last - first + 1);
    }

#ifndef __EMSCRIPTEN__
    std::string settingsPath()
    {
        return std::string(GetApplicationDirectory()) + "settings.txt";
    }
#endif
}

std::string PlayerSettings::toText() const
{
    std::ostringstream out;
    out << "master = " << master << "\n";
    out << "music = " << music << "\n";
    out << "effects = " << effects << "\n";
    return out.str();
}

PlayerSettings PlayerSettings::fromText(const std::string& text)
{
    PlayerSettings settings;
    std::istringstream in(text);
    std::string line;
    while (std::getline(in, line))
    {
        std::size_t equals = line.find('=');
        if (equals == std::string::npos)
        {
            continue;
        }
        std::string name = trim(line.substr(0, equals));
        std::string value = trim(line.substr(equals + 1));
        if (value.empty() || !std::all_of(value.begin(), value.end(), [](char c) { return std::isdigit((unsigned char)c) != 0; }) || value.size() > 3)
        {
            continue;
        }
        int number = std::clamp(std::stoi(value), 0, MAX_VOLUME);
        if (name == "master")
        {
            settings.master = number;
        }
        else if (name == "music")
        {
            settings.music = number;
        }
        else if (name == "effects")
        {
            settings.effects = number;
        }
    }
    return settings;
}

PlayerSettings PlayerSettings::load()
{
#ifdef __EMSCRIPTEN__
    char* pText = jsLoadSettings();
    std::string text = pText != nullptr ? pText : "";
    free(pText);
    return fromText(text);
#else
    std::ifstream file(settingsPath());
    std::stringstream text;
    text << file.rdbuf();
    return fromText(text.str());
#endif
}

void PlayerSettings::save() const
{
#ifdef __EMSCRIPTEN__
    jsSaveSettings(toText().c_str());
#else
    std::ofstream file(settingsPath());
    file << toText();
#endif
}
