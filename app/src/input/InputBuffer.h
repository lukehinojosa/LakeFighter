#pragma once

#include <array>

#include "InputTypes.h"

// The last second of input, one frame per fixed step, which the motion parser reads to find specials
class InputBuffer
{
public:
    static constexpr int CAPACITY = 60;

    void push(const InputFrame& frame);
    void clear();

    int size() const { return mCount; }

    // 0 is the newest frame; anything older than what's stored reads as neutral with nothing held
    const InputFrame& get(int framesAgo) const;

    // Every field, for checksums and snapshots of a fighter (see combat/StateVisit.h)
    template<typename V>
    void visitState(V& v)
    {
        for (InputFrame& frame : mFrames)
        {
            v.value(frame.direction);
            v.value(frame.held);
            v.value(frame.pressed);
            v.value(frame.released);
        }
        v.value(mNewest);
        v.value(mCount);
    }

private:
    std::array<InputFrame, CAPACITY> mFrames{};
    int mNewest = -1;
    int mCount = 0;
};
