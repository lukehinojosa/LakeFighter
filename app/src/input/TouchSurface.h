#pragma once

#include <vector>

#include "TouchControls.h"

// Starts listening for fingers on the web page's canvas, in place of raylib's own touch handling, which can mix up
// which finger lifted. Does nothing outside the browser.
void installTouchSurface();

// The fingers on the screen now, in window pixels; always empty outside the browser
const std::vector<TouchPoint>& getTouchPoints();
