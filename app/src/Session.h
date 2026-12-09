#pragma once

#include <array>

#include "input/InputDevice.h"

// What the game remembers for as long as it runs, across every visit to every scene. Game owns it and hands a
// reference to each scene that needs it when adding the scene.
struct Session
{
    int trainingVisits = 0;
    int arcadeStage = 0; // Where the next arcade run starts, picked on the title's stage select
    int players = 1; // Two once both seats on the multiplayer screen are taken
    std::array<InputDevice, 2> devices{}; // What each player is using, while two play
};
