#pragma once

// Directions use numpad notation: 5 is neutral, 4 and 6 are left and right, 2 and 8 are down and up, and the
// corners are the diagonals (7 up-left, 9 up-right, 1 down-left, 3 down-right).

// Opposite directions held together cancel left and right out, while up beats down
int directionFromDigital(bool left, bool right, bool up, bool down);

// Snaps an analog stick to one of eight directions; (0, 0) is neutral. Down is +y, as raylib reports it.
int directionFromStick(float x, float y);

// The same direction for a fighter facing the other way: 6 becomes 4, 3 becomes 1
int mirrorDirection(int direction);

// -1, 0 or 1 along each axis, with up as +1
int directionX(int direction);
int directionY(int direction);
