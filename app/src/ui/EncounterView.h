#pragma once

#include "../stage/Encounter.h"

// Draws an encounter's fighters and projectiles, with enemy health bars, reattach timers and the collect prompt.
// Bodies on the ground go first, then standing enemies, then the player on top.
// hiddenSlot is a player not to draw, such as one stuck in the boss's sample bag
void drawEncounter(const Encounter& encounter, float cameraX, int tick, int uiTick, bool showBoxes, bool allowCollect,
                   bool showEnemyHealth = true, int hiddenSlot = -1);

// Each player's health bar down the top left, labelled P1 and P2 when there are two, with their meters along the bottom
void drawPlayerBars(const Encounter& encounter, float width, int tick);

// The player's health and meter, the collected count with pips, and the score
void drawEncounterHud(const Encounter& encounter, int score, int tick);

// A "+score" that floats up from each body as it's collected
class CollectPopup
{
public:
    void reset(const Encounter& encounter);
    void tick(const Encounter& encounter);
    void draw(float cameraX) const;

private:
    int mSeen = 0;
    int mFrames = 0;
    int mScore = 0;
    float mX = 0.0f;
};
