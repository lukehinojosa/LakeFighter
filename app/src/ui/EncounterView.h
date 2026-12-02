#pragma once

#include "../stage/Encounter.h"

// Draws an encounter's fighters and projectiles, with enemy health bars, reattach timers and the collect prompt.
// Bodies on the ground go first, then standing enemies, then the player on top.
void drawEncounter(const Encounter& encounter, float cameraX, int tick, int uiTick, bool showBoxes, bool allowCollect,
                   bool showEnemyHealth = true, bool showPlayer = true);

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
