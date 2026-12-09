#pragma once

#include <raylib.h>

// The game's 384x216 screen: scenes draw into it at native resolution, then it is scaled up to the window by the
// largest whole number that fits, or to fill a small screen like a phone's, with black bars around it
class PixelCanvas
{
public:
    static constexpr int WIDTH = 384;
    static constexpr int HEIGHT = 216;

    // Needs the window to exist
    void load();
    void unload();

    // Everything drawn between these lands on the canvas, in canvas pixels
    void begin() const;
    void end() const;

    // Draws the canvas into the window
    void present() const;

    // Where the canvas sits in the window, for drawing overlays that line up with it
    Rectangle getScreenRect() const;

    // A window position, such as the mouse, in canvas pixels
    Vector2 toCanvas(Vector2 windowPoint) const;

private:
    RenderTexture2D mTarget{};
    bool mLoaded = false;
};
