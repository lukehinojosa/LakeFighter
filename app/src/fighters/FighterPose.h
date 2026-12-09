#pragma once

class Fighter;

// How a fighter's body should be bent this frame, worked out from what it is doing: a lean, squash and stretch, a
// nudge, and how far it has toppled over. Drawing applies it; nothing here affects the fight.
struct FighterPose
{
    float tilt = 0.0f; // Degrees about the feet, positive leaning toward the way it faces
    float spin = 0.0f; // Degrees about the middle of the body, for rolls and tumbles, positive rolling forward
    float scaleX = 1.0f; // Squash and stretch, about the feet
    float scaleY = 1.0f;
    float offsetX = 0.0f; // World pixels toward the way it faces
    float offsetY = 0.0f; // World pixels up
    float lying = 0.0f; // 0 upright, 1 flat on its back
    float foot = 0.0f; // Where the foot pokes out under the shell, -1 behind to 1 in front
    bool footOut = false;
    bool eyesShut = false;
};

FighterPose poseFor(const Fighter& fighter);
