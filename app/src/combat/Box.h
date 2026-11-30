#pragma once

#include <algorithm>

// A box relative to a fighter's feet: x points the way the fighter faces, y points up
struct Box
{
    float x = 0.0f;
    float y = 0.0f;
    float w = 0.0f;
    float h = 0.0f;
};

// A box in world space, with y up from the floor
struct Rect
{
    float left = 0.0f;
    float bottom = 0.0f;
    float right = 0.0f;
    float top = 0.0f;
};

inline Rect toWorld(const Box& box, float originX, float originY, int facing)
{
    float x1 = originX + facing * box.x;
    float x2 = originX + facing * (box.x + box.w);
    return Rect{ std::min(x1, x2), originY + box.y, std::max(x1, x2), originY + box.y + box.h };
}

inline bool overlaps(const Rect& a, const Rect& b)
{
    return a.left < b.right && b.left < a.right && a.bottom < b.top && b.bottom < a.top;
}
