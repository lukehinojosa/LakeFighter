#pragma once

// The dojo: a bright dance studio with a maple floor, white walls with a whiteboard and a door, and a grey wall
// lined with mirrors under fluorescent lights. Drawn in canvas pixels.
namespace DojoBackdrop
{
    constexpr int EYE_Y = 64; // Canvas row level with the viewer's eye, where the floor and ceiling would meet
    constexpr int WALL_BASE_Y = 108; // Canvas row where the back wall meets the floor
    constexpr int WALL_TOP_Y = 22; // Canvas row where the back wall meets the ceiling

    // cameraX is the world x at the canvas's left edge; time turns the fan
    void draw(float cameraX, float stageWidth, float time);
}
