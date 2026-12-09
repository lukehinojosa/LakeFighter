#pragma once

#include <array>

#include "input/InputDevice.h"
#include "settings/PlayerSettings.h"
#include "versus/VersusMatch.h"

// Who plays a versus match and how, handed to the versus scene when it opens
struct VersusSetup
{
    int players = 2;
    std::array<int, 4> teams{ 0, 1, 0, 1 }; // Each player's team, 0 on the left
    MatchRules rules;
};

// What the game remembers for as long as it runs, across every visit to every scene. Game owns it and hands a
// reference to each scene that needs it when adding the scene.
struct Session
{
    int trainingVisits = 0;
    int arcadeStage = 0; // Where the next arcade run starts, picked on the title's stage select
    int players = 1; // Two or four once the seats on the multiplayer screen are taken
    std::array<InputDevice, 4> devices{}; // What each player is using, while several play
    PlayerSettings settings; // Volumes and such from the settings screen, loaded at start
};
