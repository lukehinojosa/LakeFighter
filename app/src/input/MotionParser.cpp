#include "MotionParser.h"

#include <array>

#include "Direction.h"

namespace
{
    // For charge inputs, any direction leaning the same way counts: holding 1 charges 4 just like 4 does
    bool sameSide(int direction, int target)
    {
        return directionX(direction) == directionX(target) && directionX(target) != 0;
    }

    bool parseButtons(const std::string& text, ButtonMask& out)
    {
        const ButtonMask shell = maskOf(Button::LS) | maskOf(Button::MS) | maskOf(Button::HS);
        const ButtonMask foot = maskOf(Button::LF) | maskOf(Button::MF) | maskOf(Button::HF);
        if (text == "S")
        {
            out = shell;
        }
        else if (text == "F")
        {
            out = foot;
        }
        else
        {
            for (int index = 0; index < 6; ++index)
            {
                if (text == buttonLabel((Button)index))
                {
                    out = maskOf((Button)index);
                    return true;
                }
            }
            return false;
        }
        return true;
    }

    int findCharge(const InputBuffer& buffer, const Command& command, const MotionWindows& windows)
    {
        int release = command.motion.empty() ? 6 : command.motion.back();
        for (int end = 0; end <= windows.button; ++end)
        {
            if (!sameSide(buffer.get(end).direction, release) || sameSide(buffer.get(end + 1).direction, release))
            {
                continue;
            }
            int start = -1;
            for (int ago = end + 1; ago <= end + windows.chargeGrace; ++ago)
            {
                if (sameSide(buffer.get(ago).direction, command.chargeDirection))
                {
                    start = ago;
                    break;
                }
            }
            if (start < 0)
            {
                continue;
            }
            int held = 0;
            while (start + held < buffer.size() && sameSide(buffer.get(start + held).direction, command.chargeDirection))
            {
                ++held;
            }
            if (held >= windows.chargeFrames)
            {
                return end;
            }
        }
        return -1;
    }
}

std::string parseCommand(const std::string& text, Command& out)
{
    Command command;
    size_t index = 0;
    if (index < text.size() && text[index] == '[')
    {
        if (text.size() < 3 || text[2] != ']' || text[1] < '1' || text[1] > '9' || text[1] == '5')
        {
            return "a charge is written like [4]6S";
        }
        command.chargeDirection = text[1] - '0';
        index = 3;
    }
    while (index < text.size() && text[index] >= '1' && text[index] <= '9')
    {
        command.motion.push_back(text[index] - '0');
        ++index;
    }
    if (command.motion.empty())
    {
        return "'" + text + "' has no directions";
    }
    if (!parseButtons(text.substr(index), command.buttons))
    {
        return "'" + text + "' must end in a button: S, F, LS, MS, HS, LF, MF or HF";
    }
    out = command;
    return "";
}

int findMotion(const InputBuffer& buffer, const Command& command, const MotionWindows& windows)
{
    if (command.isCharge())
    {
        return findCharge(buffer, command, windows);
    }

    // reach[ago] says the steps so far can be matched with the current step landing on that frame
    const int frames = InputBuffer::CAPACITY;
    std::array<bool, InputBuffer::CAPACITY> reach{};
    for (size_t step = 0; step < command.motion.size(); ++step)
    {
        std::array<bool, InputBuffer::CAPACITY> next{};
        for (int ago = 0; ago < frames; ++ago)
        {
            if (buffer.get(ago).direction != command.motion[step] || ago >= buffer.size())
            {
                continue;
            }
            if (step == 0)
            {
                next[ago] = true;
                continue;
            }
            for (int earlier = ago + 1; earlier <= ago + windows.perStep && earlier < frames; ++earlier)
            {
                if (reach[earlier])
                {
                    next[ago] = true;
                    break;
                }
            }
        }
        reach = next;
    }

    // The last direction must have been entered within the button window, not just held through it
    int last = command.motion.back();
    for (int ago = 0; ago <= windows.button && ago < frames; ++ago)
    {
        if (reach[ago] && buffer.get(ago + 1).direction != last)
        {
            return ago;
        }
    }
    return -1;
}
