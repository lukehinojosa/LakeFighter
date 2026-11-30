#include "Direction.h"

#include <cmath>

namespace
{
    int fromAxes(int x, int y)
    {
        return 5 + x + 3 * y;
    }
}

int directionFromDigital(bool left, bool right, bool up, bool down)
{
    int x = (right ? 1 : 0) - (left ? 1 : 0);
    int y = 0;
    if (up)
    {
        y = 1;
    }
    else if (down)
    {
        y = -1;
    }
    return fromAxes(x, y);
}

int directionFromStick(float x, float y)
{
    if (x == 0.0f && y == 0.0f)
    {
        return 5;
    }

    // Eight equal slices, starting from straight right and going counter-clockwise
    const int slices[8] = { 6, 9, 8, 7, 4, 1, 2, 3 };
    const float sliceAngle = 3.14159265f / 4.0f;
    float angle = std::atan2(-y, x);
    int slice = (static_cast<int>(std::lround(angle / sliceAngle)) + 8) % 8;
    return slices[slice];
}

int mirrorDirection(int direction)
{
    return fromAxes(-directionX(direction), directionY(direction));
}

int directionX(int direction)
{
    return (direction - 1) % 3 - 1;
}

int directionY(int direction)
{
    return (direction - 1) / 3 - 1;
}
