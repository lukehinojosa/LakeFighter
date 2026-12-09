#include "ArcadeData.h"

std::string ArcadeData::load(const std::function<std::string(const std::string&)>& findFile)
{
    ArcadeData loaded;
    std::string error = loadCharacterFile(findFile("characters/lampsilis.yaml"), loaded.player);
    for (const std::string& file : arcadeStageFiles())
    {
        if (!error.empty())
        {
            break;
        }
        StageData stage;
        error = loadStageFile(findFile(file), stage);
        loaded.stages.push_back(std::move(stage));
    }
    auto loadEnemy = [&](const std::string& name) {
        if (error.empty() && !name.empty() && loaded.enemies.find(name) == loaded.enemies.end())
        {
            error = loadCharacterFile(findFile("characters/" + name + ".yaml"), loaded.enemies[name]);
        }
    };
    for (const StageData& stage : loaded.stages)
    {
        loadEnemy(stage.juvenile);
        loadEnemy(stage.finale.rival);
        for (const ScreenData& screen : stage.screens)
        {
            for (const std::string& name : screen.enemies)
            {
                loadEnemy(name);
            }
        }
    }
    if (error.empty())
    {
        *this = std::move(loaded);
    }
    return error;
}

std::map<std::string, const CharacterData*> ArcadeData::enemyLookup() const
{
    std::map<std::string, const CharacterData*> lookup;
    for (const auto& entry : enemies)
    {
        lookup[entry.first] = &entry.second;
    }
    return lookup;
}
