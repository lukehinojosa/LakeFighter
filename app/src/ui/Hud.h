#pragma once

#include <raylib.h>

// A health bar with the fighter's name under it; ratio is the health left, from 0 to 1
void drawHealthBar(float x, float y, float width, float ratio, bool fillFromRight, const char* name);

// Lure meter along the bottom; it flashes once a full bar is ready for Lure Frenzy
void drawMeterBar(float x, float y, float width, int meter, bool fillFromRight, int tick);
