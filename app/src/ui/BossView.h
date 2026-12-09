#pragma once

#include "../boss/TransectBoss.h"
#include "../stage/Encounter.h"

// The researcher standing in the lake with his arms reaching to the hands, shadows of coming smacks and quadrats,
// and ripples of coming swipes.
// Drawn before the fighters, so the player stands in front of the arms.
void drawBossBehind(const TransectBoss& boss, float cameraX, int uiTick);

// Quadrat frames, the dropped clipboard, the gloved hands, the sample bag with its mash prompt, and each hand's
// stagger meter
void drawBossHands(const TransectBoss& boss, float cameraX, int uiTick, bool showBoxes);

// The players' health and meter, the boss's health, and the score
void drawBossHud(const TransectBoss& boss, const Encounter& encounter, int score, int tick);
