#pragma once

#include <string>
#include <vector>

#include "InputBuffer.h"
#include "InputTypes.h"

// A special move's input, read from text such as "236S", "623HS", "[4]6S" or "236236S". Directions are relative to
// the way the fighter faces, so 6 is always forward.
struct Command
{
    std::vector<int> motion; // Numpad steps in order, such as 2, 3, 6
    int chargeDirection = 0; // For charge inputs like [4]6: the direction to hold first
    ButtonMask buttons = 0; // Any one of these, pressed on the last step, triggers the command

    bool isCharge() const { return chargeDirection != 0; }
};

// Returns an empty string on success, or what is wrong with the text
std::string parseCommand(const std::string& text, Command& out);

// Timing windows, in frames, for reading commands out of the buffer
struct MotionWindows
{
    int button = 12; // The last step may come this many frames before the button press
    int perStep = 10; // Each step may come this many frames before the next
    int chargeFrames = 40; // Frames the charge direction must be held
    int chargeGrace = 8; // Frames allowed between letting go of the charge and pressing forward
};

// Finds a command in a buffer of facing-relative frames, where frame 0 holds the button press. Returns how many
// frames ago the motion finished, or -1 when it isn't there. Sloppy inputs, such as 1236 or 2366, still count.
int findMotion(const InputBuffer& buffer, const Command& command, const MotionWindows& windows = {});
