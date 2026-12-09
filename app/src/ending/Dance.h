#pragma once

// The victory music's beats and how big each part of it feels, so the party can follow along
namespace VictorySong
{
    constexpr double BEATS_PER_SECOND = 168.0 / 60.0;
    constexpr int BARS = 76;

    double beatAt(double seconds);

    // From 0 for the quietest parts to 1 for the biggest
    float energyAt(double seconds);
}

// How one dancer is standing at a moment
struct DancePose
{
    float x = 0.0f; // Pixels to the side of their spot
    float lift = 0.0f; // Pixels off the lake bed
    float lean = 0.0f; // Degrees, positive to the right
    float stretch = 1.0f; // Taller above 1, squashed below
    float turn = 1.0f; // 1 facing us, 0 side on, -1 facing away
    float leftArm = 0.0f; // 0 down to 1 raised
    float rightArm = 0.0f;
    float mouth = 0.0f; // 0 closed to 1 wide open
};

// Everyone does the same move together, with a new one every four bars and a gentle sway in quiet parts. Dancers are
// numbered from the left, for moves that ripple across them.
DancePose danceAt(double beat, int dancer, float energy);
