#pragma once

#include <string>

#include "../stage/StageDirector.h"
#include "EncounterView.h"

// How an arcade run is drawn, for the arcade and for the arcade played online
struct ArcadeViewOptions
{
    long long ticks = 0; // Fixed steps, for animation
    int uiTick = 0;
    bool showBoxes = false;
    float time = 0.0f; // Seconds, for the water and clouds
    std::string advanceLabel; // The button that moves past the tally, such as "Enter"
    std::string continueHint; // Shown under the continue countdown when no menu offers the choice
};

void drawArcadeWorld(const StageDirector& director, const CollectPopup& popup, const ArcadeViewOptions& options);
void drawArcadeHud(const StageDirector& director, const ArcadeViewOptions& options);
void drawArcadePhase(const StageDirector& director, const ArcadeViewOptions& options); // Cards, hints, the tally and endings
