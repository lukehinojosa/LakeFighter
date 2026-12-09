#pragma once

// One moment of the native mussels' party at the bottom of the lake
struct PartyFrame
{
    double beat = 0.0; // Beats into the music
    float energy = 0.0f; // How big the music feels, 0 to 1
    float time = 0.0f; // Seconds, for everything that doesn't keep to the beat
    float sunk = 1.0f; // 0 just under the surface, 1 down at the party
};

void drawParty(const PartyFrame& frame);
