#pragma once

#include <functional>
#include <map>
#include <string>
#include <vector>

#include "../combat/MoveData.h"
#include "StageData.h"

// Everything an arcade run reads from config: the player's character, the stages in order, and every enemy, rival
// and juvenile they name
struct ArcadeData
{
    CharacterData player;
    std::vector<StageData> stages;
    std::map<std::string, CharacterData> enemies; // By character file name

    // findFile turns a config path such as "stages/stage1.yaml" into one that opens. Returns an error, or "".
    std::string load(const std::function<std::string(const std::string&)>& findFile);

    // The enemies by name, pointing into this, for a stage director
    std::map<std::string, const CharacterData*> enemyLookup() const;
};
