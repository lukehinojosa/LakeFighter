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
    float pushbackHit = 10.0f;
    float pushbackBlock = 12.0f;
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

// A fighter's movement numbers, body boxes and moves. Speeds are in units per frame.
struct CharacterData
{
    std::string name = "Fighter";
    int health = 1000;
    float walkForward = 4.0f;
    float walkBack = 3.2f;
    int dashForwardFrames = 18;
    float dashForwardDistance = 150.0f;
    int dashBackFrames = 22;
    float dashBackDistance = 130.0f;
    int prejump = 4;
    float jumpVelocity = 17.0f;
    float jumpForwardSpeed = 4.5f;
    float gravity = 0.9f;
    int landing = 3;
    int knockdownFrames = 40;
    int getupFrames = 20;
    float pushboxWidth = 70.0f;
    Box hurtStanding{ -45.0f, 0.0f, 90.0f, 150.0f };
    Box hurtCrouching{ -50.0f, 0.0f, 100.0f, 95.0f };
    Box hurtAirborne{ -40.0f, 10.0f, 80.0f, 130.0f };
    std::map<std::string, MoveData> moves;

    // Null when the character has no move by that name
    const MoveData* findMove(const std::string& moveName) const;
};

// Both return an empty string on success, or a description of what went wrong (leaving `out` untouched)
std::string loadCharacterFile(const std::string& path, CharacterData& out);
std::string loadCharacterText(const std::string& yamlText, CharacterData& out);
