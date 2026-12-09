#pragma once

#include <raylib.h>

#include "../combat/Arena.h"
#include "../combat/Box.h"
#include "../fighters/Fighter.h"

// Maps world pixels (floor at y = 0, y up) to canvas pixels, following a camera that slides along the stage
struct StageView
{
    static constexpr float FLOOR_Y = 198.0f; // Canvas row the fighters stand on

    float cameraX = 0.0f; // World x at the canvas's left edge, always a whole pixel
    float floorY = FLOOR_Y;

    // Centres the camera between the fighters, kept inside the stage
    static StageView follow(float focusX, float stageWidth, int canvasWidth);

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

// The players' lampmussels: the first golden, the second a mossier green, so two can be told apart
const FighterLook& playerLook(int player);
Color playerColor(int player); // For their tags and labels

// "P1" to "P4", or the given label, over a player's head in their colour
void drawPlayerTag(const Fighter& fighter, const StageView& view, int player, const char* pLabel = nullptr);

// shake nudges the body sideways, for the freeze frames of a hit
void drawFighter(const Fighter& fighter, const StageView& view, const FighterLook& look, float shake);

// Hurtboxes in blue, hitboxes in red, the pushbox in grey
void drawFighterBoxes(const Fighter& fighter, const StageView& view);

// A drifting cloud of glochidia larvae; tick animates the swirl
void drawProjectile(const Arena::Projectile& projectile, const StageView& view, int tick);

// The mantle lure flashing in front of a fighter while their super freezes the action
void drawLureFlash(const Fighter& fighter, const StageView& view, int frame);
