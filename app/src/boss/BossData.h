#pragma once

// How the Transect's hands fight, read from a stage's boss section
struct BossData
{
    int health = 2400;
    int staggerMax = 350; // Damage a hand takes before it slumps to the floor
    int staggerFrames = 240; // How long a staggered hand lies open
    int restMin = 60; // Frames between one attack ending and the next starting
    int restMax = 110;
    float grabChance = 0.35f; // The rest are smacks

    int smackTelegraph = 60; // The shadow on the floor before the hand comes down
    int smackTrack = 40; // The shadow follows the player for this long, then holds still
    int smackDamage = 110;
    float smackWidth = 56.0f;
    int smackFlatFrames = 50; // Lying flat after impact, the best time to hit it

    int grabWindup = 45; // Lowering to the floor at the edge of the screen
    float grabSpeed = 3.5f; // Sweeping along the floor, in pixels per frame
    int grabHoldFrames = 300; // Mashing out of the sample bag must happen within this
    int grabEscapePresses = 14;
    int grabDamagePerSecond = 30;
    int grabSlamDamage = 140; // When the player doesn't get out in time
    int grabOpenFrames = 60; // A missed or escaped grab leaves the hand open this long
};
