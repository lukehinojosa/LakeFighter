#pragma once

#include <raylib.h>

#include "../input/InputHistory.h"
#include "../input/InputTypes.h"

// Training-mode input readout: a stick with the six attack buttons, and a scrolling log of recent inputs
class InputDisplay
{
public:
    // Once per fixed step, with that step's input
    void record(const InputFrame& frame) { mHistory.record(frame); }
    void clear() { mHistory.clear(); }

    // The stick and buttons as they are right now, with topLeft as the panel's corner
    void drawLive(const InputFrame& frame, Vector2 topLeft) const;

    // The log, newest at the top
    void drawHistory(Vector2 topLeft, int maxRows) const;

private:
    InputHistory mHistory;
};

// An arrow for a numpad direction, or a dot for neutral
void drawDirectionArrow(Vector2 center, float size, int direction, Color color);
