#pragma once

#include <raylib.h>

#include "../combat/Box.h"
#include "../fighters/Fighter.h"

// Maps world units (floor at y = 0, y up) to the screen, following a camera that slides along the stage
struct StageView
{
    float scale = 1.0f;
    float cameraX = 0.0f; // World x at the middle of the screen
    float floorY = 0.0f; // Screen y of the floor
    float screenWidth = 0.0f;

    // Fits the stage's height to the screen and centres the camera between the fighters, kept inside the stage
    static StageView follow(float focusX, float stageWidth, int screenWidth, int screenHeight);

    Vector2 toScreen(float x, float y) const;
    Rectangle toScreen(const Rect& rect) const;
};

// How a placeholder fighter is coloured until real sprites exist
struct FighterLook
{
    Color shell;
    Color pattern;
    bool striped = false; // Zigzag bands like a zebra mussel, instead of rays like a lampmussel
};

// shake nudges the body sideways, for the freeze frames of a hit
void drawFighter(const Fighter& fighter, const StageView& view, const FighterLook& look, float shake);

// Hurtboxes in blue, hitboxes in red, the pushbox in grey
void drawFighterBoxes(const Fighter& fighter, const StageView& view);
