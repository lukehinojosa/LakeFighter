#pragma once

#include <map>
#include <string>
#include <vector>

#include "Box.h"

// How a move must be blocked: mid either way, low only crouching, high only standing
enum class Guard
{
    Mid,
    Low,
    High
};

// A box that exists from frame `first` to frame `last` of a move, counting the move's first frame as 1
struct TimedBox
{
    int first = 1;
    int last = 1;
    Box box;

    bool covers(int frame) const { return frame >= first && frame <= last; }
};

// One attack's frame data. A move lasts startup + active + recovery frames; startup counts only the frames
// before the first active one.
struct MoveData
{
    std::string name;
    int startup = 1;
    int active = 1;
    int recovery = 1;
    int damage = 0;
    int hitstun = 0;
    int blockstun = 0;
    int hitstop = 8;
    float pushbackHit = 4.0f;
    float pushbackBlock = 5.0f;
    Guard guard = Guard::Mid;
    bool knockdown = false;
    bool chain = false; // Can be cancelled into a light normal once it connects
    bool specialCancel = false; // Can be cancelled into a special once it connects (specials arrive in M2)
    bool foot = false; // Drawn as a foot attack rather than a shell attack
    std::vector<TimedBox> hitboxes;
    std::vector<TimedBox> hurtboxes;

    int firstActive() const { return startup + 1; }
    int lastActive() const { return startup + active; }
    int totalFrames() const { return startup + active + recovery; }
};

// A fighter's movement numbers, body boxes and moves. Distances are in game pixels, speeds in pixels per frame.
struct CharacterData
{
    std::string name = "Fighter";
    int health = 1000;
    float walkForward = 1.6f;
    float walkBack = 1.3f;
    int dashForwardFrames = 18;
    float dashForwardDistance = 60.0f;
    int dashBackFrames = 22;
    float dashBackDistance = 52.0f;
    int prejump = 4;
    float jumpVelocity = 6.8f;
    float jumpForwardSpeed = 1.8f;
    float gravity = 0.36f;
    int landing = 3;
    int knockdownFrames = 40;
    int getupFrames = 20;
    float airHitLaunch = 3.2f; // Upward speed when hit out of the air
    float knockdownLaunch = 2.4f; // Upward speed when swept off the ground
    float knockback = 1.2f; // Backward speed while flying from either
    float pushboxWidth = 28.0f;
    Box hurtStanding{ -18.0f, 0.0f, 36.0f, 60.0f };
    Box hurtCrouching{ -20.0f, 0.0f, 40.0f, 38.0f };
    Box hurtAirborne{ -16.0f, 4.0f, 32.0f, 52.0f };
    std::map<std::string, MoveData> moves;

    // Null when the character has no move by that name
    const MoveData* findMove(const std::string& moveName) const;
};

// Both return an empty string on success, or a description of what went wrong (leaving `out` untouched)
std::string loadCharacterFile(const std::string& path, CharacterData& out);
std::string loadCharacterText(const std::string& yamlText, CharacterData& out);
