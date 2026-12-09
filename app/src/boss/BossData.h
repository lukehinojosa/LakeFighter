#pragma once

#include <string>
#include <vector>

// How the Transect's hands fight, read from a stage's boss section
struct BossData
{
    int health = 2400;
    int staggerMax = 350; // Damage a hand takes before it slumps to the floor
    int staggerFrames = 240; // How long a staggered hand lies open
    int restMin = 60; // Frames between one attack ending and the next starting
    int restMax = 110;
    float grabChance = 0.35f; // The rest are smacks
    int wadeFrames = 0; // The researcher wading in from far out on the lake before the hands come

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

    float phase2At = 0.5f; // Share of health left when phase 2 starts
    int phase2TransitionFrames = 150; // The hands pull up and the researcher repositions
    int phase2RestMin = 40;
    int phase2RestMax = 80;
    float phase2GrabChance = 0.4f; // The rest are swipes
    float doubleGrabChance = 0.35f; // Both hands at once, from opposite sides
    int phase2GrabWindup = 30;
    float phase2GrabSpeed = 5.0f;

    int swipeWindup = 50; // Ruggles, the researcher's dog, barking off screen on the side he will run in from
    float swipeSpeed = 7.0f;
    int swipeDamage = 120;
    int swipePauseFrames = 45; // Digging on the far side after overshooting
    float swipeHighChance = 0.5f; // Leaps are crouched under, runs along the sand jumped

    int quadratEveryMin = 300; // Frames between quadrat frames dropping in phase 2
    int quadratEveryMax = 500;
    int quadratWarn = 50; // Its shadow on the sand before it lands
    int quadratDamage = 60;
    int quadratFrames = 420; // How long it lies on the sand in the way

    std::vector<std::string> phase2Hints;
};
