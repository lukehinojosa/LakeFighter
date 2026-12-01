#pragma once

#include <string>

#include <raylib.h>

const Color kHudText{ 255, 240, 214, 255 };
const Color kHudShadow{ 20, 14, 34, 255 };
const Color kHudHighlight{ 255, 200, 90, 255 };
const Color kHudWarning{ 255, 130, 110, 255 };

// Text with a one-pixel drop shadow; the centred form centres it across the canvas
void drawShadowText(const std::string& line, int x, int y, Color color, int size = 10);
void drawShadowTextCentred(const std::string& line, int y, Color color, int size = 10);

// Breaks text across lines no wider than maxWidth, such as a long file path in an error
void drawShadowTextWrapped(const std::string& text, int x, int y, int maxWidth, Color color);

// A health bar with the fighter's name under it; ratio is the health left, from 0 to 1
void drawHealthBar(float x, float y, float width, float ratio, bool fillFromRight, const char* name);

// Lure meter along the bottom; it flashes once a full bar is ready for Lure Frenzy
void drawMeterBar(float x, float y, float width, int meter, bool fillFromRight, int tick);
