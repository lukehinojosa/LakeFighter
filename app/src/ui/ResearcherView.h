#pragma once

#include <raylib.h>

#include "../boss/Researcher.h"

// Where his shoulders ended up, so the arms can reach from them to the hands
struct ResearcherShoulders
{
    Vector2 left{};
    Vector2 right{};
};

// The researcher standing waist deep just off the beach: cap, grey stubble, navy tee. screenX is his middle on the
// canvas. Drawn after the lake and before his arms.
ResearcherShoulders drawResearcher(const ResearcherPose& pose, float screenX, int uiTick);

// A bare arm from the shoulder to the wrist, with the tee's short sleeve at the top
void drawResearcherArm(Vector2 shoulder, Vector2 wrist);
void drawResearcherHand(Vector2 wrist);

// His legs below the waist, in khaki shorts, for when he is out of the water. step lifts one foot then the other.
void drawResearcherLegs(float screenX, float step);

enum class RugglesMove
{
    Run,
    Leap,
    Dig
};

// The researcher's dog: shaggy, dark brown, light blue harness. bottom is under his middle, facing is 1 for right
// and -1 for left, and frames runs his legs.
void drawRuggles(Vector2 bottom, int facing, RugglesMove move, int frames, bool flash);
