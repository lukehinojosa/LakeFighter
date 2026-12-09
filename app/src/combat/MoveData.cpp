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

    FrameRange readRange(const YAML::Node& node, const std::string& where)
    {
        FrameRange range;
        if (!node)
        {
            return range;
        }
        if (!node.IsSequence() || node.size() != 2)
        {
            throw std::runtime_error(where + ": frames are written [first, last]");
        }
        range.first = node[0].as<int>();
        range.last = node[1].as<int>();
        return range;
    }

    MoveKind readKind(const YAML::Node& node, const std::string& where)
    {
        std::string text = node ? node.as<std::string>() : "normal";
        if (text == "normal")
        {
            return MoveKind::Normal;
        }
        if (text == "special")
        {
            return MoveKind::Special;
        }
        if (text == "super")
        {
            return MoveKind::Super;
        }
        if (text == "throw")
        {
            return MoveKind::Throw;
        }
        throw std::runtime_error(where + ": kind must be normal, special, super or throw");
    }

    // A hitbox entry can change any part of the move's hit, for moves whose hits differ
    HitData readHit(const YAML::Node& node, HitData hit, const std::string& where)
    {
        readValue(node, "damage", hit.damage);
        readValue(node, "hitstun", hit.hitstun);
        readValue(node, "blockstun", hit.blockstun);
        readValue(node, "hitstop", hit.hitstop);
        readValue(node, "pushback_hit", hit.pushbackHit);
        readValue(node, "pushback_block", hit.pushbackBlock);
        readValue(node, "knockdown", hit.knockdown);
        if (node["guard"])
        {
            hit.guard = readGuard(node["guard"], where);
        }
        return hit;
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
            readValue(entry, "group", timed.group);
            if (timed.group < 0 || timed.group > 31)
            {
                throw std::runtime_error(where + ": group must be 0 to 31");
            }
            timed.hit = readHit(entry, move.baseHit(), where);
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
        readValue(node, "super_cancel", move.superCancel);
        move.guard = readGuard(node["guard"], where);
        move.foot = !name.empty() && name.back() == 'f';

        move.kind = readKind(node["kind"], where);
        readValue(node, "input", move.input);
        if (!move.input.empty())
        {
            std::string error = parseCommand(move.input, move.command);
            if (!error.empty())
            {
                throw std::runtime_error(where + ": " + error);
            }
        }
        if ((move.kind == MoveKind::Special || move.kind == MoveKind::Super) && !move.hasCommand())
        {
            throw std::runtime_error(where + ": specials and supers need an input, such as input: 236S");
        }
        readValue(node, "sound", move.sound);
        readValue(node, "meter_cost", move.meterCost);
        readValue(node, "super_freeze", move.superFreeze);
        move.invincible = readRange(node["invincible"], where);
        move.lowInvincible = readRange(node["low_invincible"], where);
        move.armor = readRange(node["armor"], where);
        readValue(node, "stop_on_contact", move.stopOnContact);
        readValue(node, "landing_recovery", move.landingRecovery);
        if (const YAML::Node motion = node["motion"])
        {
            for (const YAML::Node& entry : motion)
            {
                MoveMotion step;
                step.frames = readRange(entry["frames"], where);
                readValue(entry, "speed", step.speed);
                move.motion.push_back(step);
            }
        }
        if (const YAML::Node launch = node["launch"])
        {
            readValue(launch, "frame", move.launch.frame);
            readValue(launch, "up", move.launch.up);
            readValue(launch, "forward", move.launch.forward);
        }
        if (const YAML::Node projectile = node["projectile"])
        {
            readValue(projectile, "spawn_frame", move.projectile.spawnFrame);
            readValue(projectile, "speed", move.projectile.speed);
            readValue(projectile, "lifetime", move.projectile.lifetime);
            if (const YAML::Node origin = projectile["origin"])
            {
                move.projectile.originX = origin[0].as<float>();
                move.projectile.originY = origin[1].as<float>();
            }
            if (projectile["box"])
            {
                move.projectile.box = readBox(projectile["box"], where);
            }
            if (move.projectile.spawnFrame < 1)
            {
                throw std::runtime_error(where + ": a projectile needs spawn_frame of 1 or more");
            }
        }
        if (const YAML::Node pull = node["pull"])
        {
            move.pull.frames = readRange(pull["frames"], where);
            readValue(pull, "range", move.pull.range);
            readValue(pull, "speed", move.pull.speed);
        }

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
                TimedBox hurt = hit;
                hurt.last = move.lastActive() + move.recovery / 2;
                move.hurtboxes.push_back(hurt);
            }
        }
        return move;
    }

    void readSpan(const YAML::Node& node, const std::string& where, float& near, float& far)
    {
        if (!node)
        {
            return;
        }
        if (!node.IsSequence() || node.size() != 2)
        {
            throw std::runtime_error(where + " must be [near, far]");
        }
        near = node[0].as<float>();
        far = node[1].as<float>();
        if (near < 0.0f || far < near)
        {
            throw std::runtime_error(where + " must have 0 <= near <= far");
        }
    }

    AiProfile readAi(const YAML::Node& node, const CharacterData& data)
    {
        AiProfile ai;
        auto requireMove = [&data](const std::string& name, const std::string& where) {
            if (data.findMove(name) == nullptr)
            {
                throw std::runtime_error(where + ": there's no move called '" + name + "'");
            }
        };
        readSpan(node["spacing"], "ai.spacing", ai.spacingNear, ai.spacingFar);
        readSpan(node["wait"], "ai.wait", ai.waitNear, ai.waitFar);
        readValue(node, "hop_chance", ai.hopChance);
        readValue(node, "dash_chance", ai.dashChance);
        readValue(node, "punish", ai.punish);
        if (!ai.punish.empty())
        {
            requireMove(ai.punish, "ai.punish");
        }
        readSpan(node["punish_range"], "ai.punish_range", ai.punishNear, ai.punishFar);
        readValue(node, "anti_air", ai.antiAir);
        if (!ai.antiAir.empty())
        {
            requireMove(ai.antiAir, "ai.anti_air");
        }
        if (const YAML::Node attacks = node["attacks"])
        {
            for (const YAML::Node& entry : attacks)
            {
                AiAttack attack;
                readValue(entry, "move", attack.move);
                requireMove(attack.move, "ai.attacks");
                readSpan(entry["range"], "ai.attacks." + attack.move + ".range", attack.minRange, attack.maxRange);
                readValue(entry, "weight", attack.weight);
                ai.attacks.push_back(attack);
            }
        }
        return ai;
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
        readValue(character, "throw_tech_window", data.throwTechWindow);
        if (const YAML::Node defeat = character["on_defeat"])
        {
            std::string kind = defeat.as<std::string>();
            if (kind != "daze" && kind != "ko")
            {
                throw std::runtime_error("on_defeat must be daze or ko, not '" + kind + "'");
            }
            data.dazeWhenDefeated = kind == "daze";
        }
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
        if (const YAML::Node ai = root["ai"])
        {
            data.ai = readAi(ai, data);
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

HitData MoveData::baseHit() const
{
    HitData hit;
    hit.damage = damage;
    hit.hitstun = hitstun;
    hit.blockstun = blockstun;
    hit.hitstop = hitstop;
    hit.pushbackHit = pushbackHit;
    hit.pushbackBlock = pushbackBlock;
    hit.guard = guard;
    hit.knockdown = knockdown;
    return hit;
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
