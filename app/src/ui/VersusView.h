#pragma once

#include <string>
#include <vector>

#include "../versus/VersusMatch.h"

// Drawing for a versus match, shared by local and online play. names gives each player's label, such as "P1"; an
// empty list uses P1 to P4.

// The beach, the fighters in their players' colours with a tag over each, and projectiles
void drawVersusWorld(const VersusMatch& match, int tick, const std::vector<std::string>& names = {});

// Health bars facing each other, a row per partner, with round wins or lives under them and the timer between
void drawVersusHud(const VersusMatch& match, int tick, const std::vector<std::string>& names = {});

// ROUND 1, FIGHT!, K.O. and who won
void drawVersusText(const VersusMatch& match, const std::vector<std::string>& names = {});
