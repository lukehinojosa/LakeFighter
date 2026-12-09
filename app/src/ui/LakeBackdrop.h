#pragma once

// The view west across Lake Champlain from the Burlington shore at sunset: the Adirondacks and Plattsburgh on the
// New York side, the open lake, and a beach of sand and rock where the fights happen. Drawn in canvas pixels.
namespace LakeBackdrop
{
    constexpr int HORIZON_Y = 104; // Canvas row where the far shore meets the water
    constexpr int SHORE_Y = 160; // Canvas row where the water meets the beach
    constexpr int FEET_Y = 198; // Canvas row the fighters stand on, where the beach scrolls at the camera's speed

    // cameraX is the world x at the canvas's left edge; time moves the water, clouds and boats
    void draw(float cameraX, float time);

    // Whether the beach is rocky rather than sandy at this world x
    bool isRockAt(float worldX);
}
