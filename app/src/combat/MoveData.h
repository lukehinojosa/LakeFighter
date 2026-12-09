#pragma once

#include <map>
#include <string>
#include <vector>

#include "../input/MotionParser.h"
#include "Box.h"

// How a move must be blocked: mid either way, low only crouching, high only standing
enum class Guard
{
    Mid,
    Low,
    High
};

enum class MoveKind
{
    Normal,
    Special,
    Super,
    Throw
};

// Frames `first` to `last` of a move, counting the move's first frame as 1; an empty range has last < first
struct FrameRange
{
    int first = 1;
    int last = 0;

    bool covers(int frame) const { return frame >= first && frame <= last; }
};

// What one hit does to the opponent. Each hitbox carries its own copy so multi-hit moves can vary their hits.
struct HitData
{
    int damage = 0;
    int hitstun = 0;
    int blockstun = 0;
    int hitstop = 8;
    float pushbackHit = 4.0f;
    float pushbackBlock = 5.0f;
    Guard guard = Guard::Mid;
    bool knockdown = false;
};

// A box that exists from frame `first` to frame `last` of a move, counting the move's first frame as 1
struct TimedBox
{
    int first = 1;
    int last = 1;
    Box box;
    int group = 0; // Hitboxes in the same group are one hit; a multi-hit move gives each hit its own group
    HitData hit;

    bool covers(int frame) const { return frame >= first && frame <= last; }
};

// Steady forward movement over some frames of a move, in pixels per frame
struct MoveMotion
{
    FrameRange frames;
    float speed = 0.0f;
};

// A move that leaves the ground: on `frame` the fighter takes off and falls back under gravity
struct MoveLaunch
{
    int frame = 0; // 0 for a move that stays on the ground
    float up = 0.0f;
    float forward = 0.0f;
};

// A projectile thrown on `spawnFrame`, starting at `origin` from the thrower's feet and flying forward
struct ProjectileData
{
    int spawnFrame = 0; // 0 for a move without one
    float speed = 3.0f;
    int lifetime = 180;
    float originX = 24.0f;
    float originY = 24.0f;
    Box box{ -8.0f, -7.0f, 16.0f, 14.0f }; // Relative to the projectile's centre
};

// Drags the opponent closer while it covers the move's frame and they are within range
struct MovePull
{
    FrameRange frames;
    float range = 0.0f;
    float speed = 0.0f;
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
    bool specialCancel = false; // Can be cancelled into a special or the super once it connects
    bool superCancel = false; // A special that can be cancelled into the super once it connects
    bool foot = false; // Drawn as a foot attack rather than a shell attack
    std::vector<TimedBox> hitboxes;
    std::vector<TimedBox> hurtboxes;

    MoveKind kind = MoveKind::Normal;
    std::string sound; // Played as the move starts, for specials and supers
    std::string input; // Command text for specials and supers, such as "236LS"
    Command command;
    int meterCost = 0;
    int superFreeze = 0; // Frames everything stops while the super flashes
    FrameRange invincible; // Can't be hit at all
    FrameRange lowInvincible; // Passes over low attacks
    FrameRange armor; // Takes the first hit in these frames without flinching, though it still does damage
    std::vector<MoveMotion> motion;
    bool stopOnContact = false; // Motion ends once the move hits or is blocked
    MoveLaunch launch;
    int landingRecovery = 0; // Frames stuck on landing after a move that left the ground
    ProjectileData projectile;
    MovePull pull;

    int firstActive() const { return startup + 1; }
    int lastActive() const { return startup + active; }
    int totalFrames() const { return startup + active + recovery; }
    bool hasCommand() const { return !command.motion.empty(); }

    // The move's own hit, which its hitboxes start from and its projectile uses
    HitData baseHit() const;
};

// One attack an enemy's AI may choose when its target is between these centre-to-centre distances. A higher
// weight makes it likelier; below 1 it also makes the AI hold back from it more often.
struct AiAttack
{
    std::string move;
    float minRange = 0.0f;
    float maxRange = 50.0f;
    float weight = 1.0f;
};

// How an enemy fights, for EnemyAI. The player's file has none.
struct AiProfile
{
    std::vector<AiAttack> attacks;
    std::string antiAir; // Swats jump-ins, or empty for none
    float spacingNear = 0.0f; // With the turn to attack, it keeps between these distances while not attacking
    float spacingFar = 45.0f;
    float waitNear = 95.0f; // Without the turn, it hangs back between these
    float waitFar = 125.0f;
    float hopChance = 0.0f; // Chance at each decision to hop toward or away instead
    std::string punish; // Used on a target stuck in recovery within punish range, or empty for none
    float punishNear = 0.0f;
    float punishFar = 60.0f;
    float dashChance = 0.0f; // Chance to dash in rather than walk when far away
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
    int throwTechWindow = 10; // Frames after being grabbed in which pressing throw breaks free
    bool dazeWhenDefeated = false; // Lies dazed at zero health, to be collected, rather than knocked out
    Box hurtStanding{ -18.0f, 0.0f, 36.0f, 60.0f };
    Box hurtCrouching{ -20.0f, 0.0f, 40.0f, 38.0f };
    Box hurtAirborne{ -16.0f, 4.0f, 32.0f, 52.0f };
    std::map<std::string, MoveData> moves;
    AiProfile ai;

    // Null when the character has no move by that name
    const MoveData* findMove(const std::string& moveName) const;
};

// Both return an empty string on success, or a description of what went wrong (leaving `out` untouched)
std::string loadCharacterFile(const std::string& path, CharacterData& out);
std::string loadCharacterText(const std::string& yamlText, CharacterData& out);
