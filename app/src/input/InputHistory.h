#pragma once

#include <deque>

#include "InputTypes.h"

// A training-mode style input log: a new line whenever the direction changes or a button is pressed, with how many
// steps it lasted
class InputHistory
{
public:
    static constexpr int MAX_ENTRIES = 20;
    static constexpr int MAX_FRAMES = 99;

    struct Entry
    {
        int direction = 5;
        ButtonMask pressed = 0;
        int frames = 1;
    };

    void record(const InputFrame& frame);
    void clear() { mEntries.clear(); }

    // Newest first
    const std::deque<Entry>& getEntries() const { return mEntries; }

private:
    std::deque<Entry> mEntries;
};
