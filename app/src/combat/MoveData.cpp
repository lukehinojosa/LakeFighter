#include "MoveData.h"

#include <stdexcept>

#include <yaml-cpp/yaml.h>

namespace
{
    Box readBox(const YAML::Node& node, const std::string& where)
    {
        if (!node || !node.IsSequence() || node.size() != 4)
        {
            throw std::runtime_error(where + ": a box is written [x, y, width, height]");
        }
        return Box{ node[0].as<float>(), node[1].as<float>(), node[2].as<float>(), node[3].as<float>() };
    }

    template <typename T>
    void readValue(const YAML::Node& parent, const char* key, T& value)
    {
        if (const YAML::Node node = parent[key])
        {
            value = node.as<T>();
        }
    }

    Guard readGuard(const YAML::Node& node, const std::string& where)
    {
        std::string text = node ? node.as<std::string>() : "mid";
        if (text == "mid")
        {
            return Guard::Mid;
        }
        if (text == "low")
        {
            return Guard::Low;
        }
        if (text == "high")
        {
            return Guard::High;
        }
        throw std::runtime_error(where + ": guard must be mid, low or high");
    }

    std::vector<TimedBox> readTimedBoxes(const YAML::Node& node, const MoveData& move, const std::string& where)
    {
        std::vector<TimedBox> boxes;
        if (!node)
        {
            return boxes;
        }
        for (const YAML::Node& entry : node)
        {
            TimedBox timed;
            timed.box = readBox(entry["box"], where);
            timed.first = move.firstActive();
            timed.last = move.lastActive();
            if (const YAML::Node frames = entry["frames"])
            {
                if (!frames.IsSequence() || frames.size() != 2)
                {
                    throw std::runtime_error(where + ": frames are written [first, last]");
                }
                timed.first = frames[0].as<int>();
                timed.last = frames[1].as<int>();
            }
            boxes.push_back(timed);
        }
        return boxes;
    }

    MoveData readMove(const std::string& name, const YAML::Node& node)
    {
        MoveData move;
        move.name = name;
        std::string where = "move '" + name + "'";
        readValue(node, "startup", move.startup);
        readValue(node, "active", move.active);
        readValue(node, "recovery", move.recovery);
        readValue(node, "damage", move.damage);
        readValue(node, "hitstun", move.hitstun);
        readValue(node, "blockstun", move.blockstun);
        readValue(node, "hitstop", move.hitstop);
        readValue(node, "pushback_hit", move.pushbackHit);
        readValue(node, "pushback_block", move.pushbackBlock);
        readValue(node, "knockdown", move.knockdown);
        readValue(node, "chain", move.chain);
        readValue(node, "special_cancel", move.specialCancel);
        move.guard = readGuard(node["guard"], where);
        move.foot = !name.empty() && name.back() == 'f';

        if (move.startup < 0 || move.active < 1 || move.recovery < 0)
        {
            throw std::runtime_error(where + ": needs startup >= 0, active >= 1 and recovery >= 0");
        }

        move.hitboxes = readTimedBoxes(node["hitboxes"], move, where);
        move.hurtboxes = readTimedBoxes(node["hurtboxes"], move, where);
        if (!node["hurtboxes"])
        {
            // Without explicit hurtboxes the attacking limb stays hittable into the first half of recovery
            for (const TimedBox& hit : move.hitboxes)
            {
                move.hurtboxes.push_back(TimedBox{ hit.first, move.lastActive() + move.recovery / 2, hit.box });
            }
        }
        return move;
    }

    CharacterData readCharacter(const YAML::Node& root)
    {
        CharacterData data;
        const YAML::Node character = root["character"];
        if (!character)
        {
            throw std::runtime_error("missing the 'character' section");
        }
        readValue(character, "name", data.name);
        readValue(character, "health", data.health);
        readValue(character, "walk_forward", data.walkForward);
        readValue(character, "walk_back", data.walkBack);
        readValue(character, "dash_forward_frames", data.dashForwardFrames);
        readValue(character, "dash_forward_distance", data.dashForwardDistance);
        readValue(character, "dash_back_frames", data.dashBackFrames);
        readValue(character, "dash_back_distance", data.dashBackDistance);
        readValue(character, "prejump", data.prejump);
        readValue(character, "jump_velocity", data.jumpVelocity);
        readValue(character, "jump_forward_speed", data.jumpForwardSpeed);
        readValue(character, "gravity", data.gravity);
        readValue(character, "landing", data.landing);
        readValue(character, "knockdown_frames", data.knockdownFrames);
        readValue(character, "getup_frames", data.getupFrames);
        readValue(character, "air_hit_launch", data.airHitLaunch);
        readValue(character, "knockdown_launch", data.knockdownLaunch);
        readValue(character, "knockback", data.knockback);
        readValue(character, "pushbox_width", data.pushboxWidth);
        if (character["hurtbox_standing"])
        {
            data.hurtStanding = readBox(character["hurtbox_standing"], "hurtbox_standing");
        }
        if (character["hurtbox_crouching"])
        {
            data.hurtCrouching = readBox(character["hurtbox_crouching"], "hurtbox_crouching");
        }
        if (character["hurtbox_airborne"])
        {
            data.hurtAirborne = readBox(character["hurtbox_airborne"], "hurtbox_airborne");
        }

        if (const YAML::Node moves = root["moves"])
        {
            for (const auto& entry : moves)
            {
                std::string name = entry.first.as<std::string>();
                data.moves[name] = readMove(name, entry.second);
            }
        }
        return data;
    }

    std::string loadFrom(const YAML::Node& root, CharacterData& out)
    {
        try
        {
            out = readCharacter(root);
            return "";
        }
        catch (const std::exception& e)
        {
            return e.what();
        }
    }
}

const MoveData* CharacterData::findMove(const std::string& moveName) const
{
    auto it = moves.find(moveName);
    return it == moves.end() ? nullptr : &it->second;
}

std::string loadCharacterFile(const std::string& path, CharacterData& out)
{
    try
    {
        return loadFrom(YAML::LoadFile(path), out);
    }
    catch (const std::exception& e)
    {
        return path + ": " + e.what();
    }
}

std::string loadCharacterText(const std::string& yamlText, CharacterData& out)
{
    try
    {
        return loadFrom(YAML::Load(yamlText), out);
    }
    catch (const std::exception& e)
    {
        return e.what();
    }
}
