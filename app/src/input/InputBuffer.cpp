#include "InputBuffer.h"

void InputBuffer::push(const InputFrame& frame)
{
    mNewest = (mNewest + 1) % CAPACITY;
    mFrames[mNewest] = frame;
    if (mCount < CAPACITY)
    {
        ++mCount;
    }
}

void InputBuffer::clear()
{
    mNewest = -1;
    mCount = 0;
}

const InputFrame& InputBuffer::get(int framesAgo) const
{
    static const InputFrame neutral{};
    if (framesAgo < 0 || framesAgo >= mCount)
    {
        return neutral;
    }
    return mFrames[(mNewest - framesAgo + CAPACITY) % CAPACITY];
}
