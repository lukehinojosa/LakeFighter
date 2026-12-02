#include "StageData.h"

#include <stdexcept>

#include <yaml-cpp/yaml.h>

namespace
{
    template <typename T>
    void readOptional(const YAML::Node& node, const char* key, T& value)
    {
        if (const YAML::Node child = node[key])
        {
            value = child.as<T>();
        }
    }

    void requireShare(float value, const char* what)
    {
        if (value < 0.0f || value > 1.0f)
        {
            throw std::runtime_error(std::string(what) + " must be between 0 and 1");
        }
    }

    AiTier readTier(const YAML::Node& node)
    {
        AiTier tier;
        if (!node)
        {
            return tier;
        }
        readOptional(node, "reaction", tier.reaction);
        readOptional(node, "block_chance", tier.blockChance);
        readOptional(node, "anti_air_chance", tier.antiAirChance);
        readOptional(node, "aggression", tier.aggression);
        readOptional(node, "decision_frames", tier.decisionFrames);
        readOptional(node, "punish_chance", tier.punishChance);
        requireShare(tier.punishChance, "ai.punish_chance");
        requireShare(tier.blockChance, "ai.block_chance");
        requireShare(tier.antiAirChance, "ai.anti_air_chance");
        requireShare(tier.aggression, "ai.aggression");
        return tier;
    }

    BossData readBoss(const YAML::Node& node)
    {
        BossData boss;
        readOptional(node, "health", boss.health);
        readOptional(node, "stagger", boss.staggerMax);
        readOptional(node, "stagger_frames", boss.staggerFrames);
        readOptional(node, "grab_chance", boss.grabChance);
        if (const YAML::Node rest = node["rest"])
        {
            boss.restMin = rest[0].as<int>();
            boss.restMax = rest[1].as<int>();
        }
        if (const YAML::Node smack = node["smack"])
        {
            readOptional(smack, "telegraph", boss.smackTelegraph);
            readOptional(smack, "track", boss.smackTrack);
            readOptional(smack, "damage", boss.smackDamage);
            readOptional(smack, "width", boss.smackWidth);
            readOptional(smack, "flat_frames", boss.smackFlatFrames);
        }
        if (const YAML::Node grab = node["grab"])
        {
            readOptional(grab, "windup", boss.grabWindup);
            readOptional(grab, "speed", boss.grabSpeed);
            readOptional(grab, "hold_frames", boss.grabHoldFrames);
            readOptional(grab, "escape_presses", boss.grabEscapePresses);
            readOptional(grab, "damage_per_second", boss.grabDamagePerSecond);
            readOptional(grab, "slam_damage", boss.grabSlamDamage);
            readOptional(grab, "open_frames", boss.grabOpenFrames);
        }
        requireShare(boss.grabChance, "boss.grab_chance");
        if (boss.health < 1 || boss.staggerMax < 1 || boss.restMin < 1 || boss.restMax < boss.restMin)
        {
            throw std::runtime_error("boss needs health and stagger of at least 1, and a rest of [min, max] with min at least 1");
        }
        if (boss.smackTelegraph < 1 || boss.grabWindup < 1 || boss.grabSpeed <= 0.0f || boss.grabEscapePresses < 1)
        {
            throw std::runtime_error("boss smack telegraph, grab windup, speed and escape_presses must be above 0");
        }
        return boss;
    }

    ScreenData readScreen(const YAML::Node& node, int index)
    {
        ScreenData screen;
        std::string where = "screen " + std::to_string(index + 1);
        const YAML::Node enemies = node["enemies"];
        if (!enemies || !enemies.IsSequence() || enemies.size() == 0)
        {
            throw std::runtime_error(where + " needs a list of enemies");
        }
        for (const YAML::Node& enemy : enemies)
        {
            screen.enemies.push_back(enemy.as<std::string>());
        }
        readOptional(node, "max_on_screen", screen.maxOnScreen);
        readOptional(node, "attackers", screen.attackers);
        if (screen.maxOnScreen < 1 || screen.attackers < 1)
        {
            throw std::runtime_error(where + ": max_on_screen and attackers must be at least 1");
        }
        if (const YAML::Node hints = node["hints"])
        {
            for (const YAML::Node& hint : hints)
            {
                screen.hints.push_back(hint.as<std::string>());
            }
        }
        return screen;
    }

    StageData readStage(const YAML::Node& root)
    {
        const YAML::Node stage = root["stage"];
        if (!stage)
        {
            throw std::runtime_error("missing the stage section");
        }
        StageData data;
        readOptional(stage, "name", data.name);
        readOptional(stage, "start", data.start);
        readOptional(stage, "heal", data.heal);
        readOptional(stage, "spawn_delay", data.spawnDelay);
        readOptional(stage, "reattach_frames", data.reattachFrames);
        readOptional(stage, "reattach_health", data.reattachHealth);
        readOptional(stage, "collect_heal", data.collectHeal);
        readOptional(stage, "juvenile", data.juvenile);
        readOptional(stage, "juvenile_every", data.juvenileEvery);
        if (data.juvenileEvery < 1)
        {
            throw std::runtime_error("juvenile_every must be at least 1");
        }
        requireShare(data.heal, "heal");
        requireShare(data.reattachHealth, "reattach_health");
        requireShare(data.collectHeal, "collect_heal");
        if (data.reattachFrames < 1)
        {
            throw std::runtime_error("reattach_frames must be at least 1");
        }
        data.tier = readTier(stage["ai"]);

        if (const YAML::Node finale = root["finale"])
        {
            readOptional(finale, "rival", data.finale.rival);
            readOptional(finale, "rounds_to_win", data.finale.roundsToWin);
            readOptional(finale, "round_seconds", data.finale.roundSeconds);
            if (data.finale.rival.empty() || data.finale.roundsToWin < 1 || data.finale.roundSeconds < 1)
            {
                throw std::runtime_error("finale needs a rival, and rounds_to_win and round_seconds of at least 1");
            }
            data.finale.tier = readTier(finale["ai"]);
        }

        if (const YAML::Node boss = root["boss"])
        {
            data.hasBoss = true;
            data.boss = readBoss(boss);
            ScreenData arena;
            if (const YAML::Node hints = boss["hints"])
            {
                for (const YAML::Node& hint : hints)
                {
                    arena.hints.push_back(hint.as<std::string>());
                }
            }
            data.screens.push_back(arena);
            return data;
        }

        const YAML::Node screens = root["screens"];
        if (!screens || !screens.IsSequence() || screens.size() == 0)
        {
            throw std::runtime_error("needs at least one screen, or a boss");
        }
        for (int index = 0; index < (int)screens.size(); ++index)
        {
            data.screens.push_back(readScreen(screens[index], index));
        }
        return data;
    }
}

const std::vector<std::string>& arcadeStageFiles()
{
    static const std::vector<std::string> files = { "stages/stage1.yaml", "stages/stage2.yaml", "stages/stage3.yaml", "stages/stage4.yaml" };
    return files;
}

std::string loadStageFile(const std::string& path, StageData& out)
{
    try
    {
        out = readStage(YAML::LoadFile(path));
        return "";
    }
    catch (const std::exception& e)
    {
        return path + ": " + e.what();
    }
}

std::string loadStageText(const std::string& yamlText, StageData& out)
{
    try
    {
        out = readStage(YAML::Load(yamlText));
        return "";
    }
    catch (const std::exception& e)
    {
        return e.what();
    }
}
