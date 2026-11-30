#include "InputHistory.h"

void InputHistory::record(const InputFrame& frame)
{
    bool startsEntry = mEntries.empty() || frame.pressed != 0 || frame.direction != mEntries.front().direction;
    if (!startsEntry)
    {
        Entry& current = mEntries.front();
        if (current.frames < MAX_FRAMES)
        {
            ++current.frames;
        }
        return;
    }

    mEntries.push_front(Entry{ frame.direction, frame.pressed, 1 });
    if ((int)mEntries.size() > MAX_ENTRIES)
    {
        mEntries.pop_back();
    }
}
