#pragma once

#include <string>
#include <vector>

#include "../fighters/EnemyAI.h"

// One locked screen of a stage, read from the stage's YAML file
struct ScreenData
{
    std::vector<std::string> enemies; // Character file names in spawn order; collecting them all clears the screen
    int maxOnScreen = 2; // Dazed bodies count
    int attackers = 1; // How many press in at once while the rest hang back
    std::vector<std::string> hints; // Shown one after another as the screen starts, such as a special's input
};

// A stretch of shoreline split into screens of 384 pixels, played one after another
struct StageData
{
    std::string name;
    float start = 0.0f; // World x of the first screen's left edge
    float heal = 0.5f; // Share of full health given back when the stage starts after another one
    int spawnDelay = 90;
    int reattachFrames = 600;
    float reattachHealth = 0.5f; // Share of full health a reattached enemy stands up with
    std::string juvenile; // Character file of the juvenile that drops off reattaching enemies, or empty for none
    int juvenileEvery = 2; // Every this many reattachments on a screen
    AiTier tier;
    std::vector<ScreenData> screens;
};

// Both return an empty string on success, or what went wrong
std::string loadStageFile(const std::string& path, StageData& out);
std::string loadStageText(const std::string& yamlText, StageData& out);
