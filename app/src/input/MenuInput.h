#pragma once

// One frame of menu navigation. Directions repeat while held, so each flag is a single step.
struct MenuInput
{
    bool up = false;
    bool down = false;
    bool left = false;
    bool right = false;
    bool confirm = false;
    bool back = false;
};
