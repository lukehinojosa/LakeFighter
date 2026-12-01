#pragma once

#include <deque>

#include "../input/InputTypes.h"

class Arena;

// How sharp an enemy is; stages pick a tier, and harder tiers react faster and guard more
struct AiTier
{
    int reaction = 20; // Frames before it notices what its target is doing
    float blockChance = 0.25f; // Chance to guard each attack it sees coming
    float antiAirChance = 0.15f; // Chance to jab a jump-in out of the air
    float aggression = 0.4f; // Chance to attack each time it decides, when in range and allowed to
    int decisionFrames = 24; // How long it sticks with a plan before rethinking
};

// Drives an enemy fighter by producing its input each step, the same way a controller drives the player. It
// approaches, pokes with a jab or a sweep, sometimes jumps in, guards some attacks and hangs back when another
// enemy has the turn to attack.
class EnemyAI
{
public:
    EnemyAI(AiTier tier, unsigned seed);

    // mayAttack: whether this enemy has the turn to press in; others keep their distance
    InputFrame think(const Arena& arena, int self, bool mayAttack);

    const AiTier& getTier() const { return mTier; }

private:
    enum class Plan
    {
        Approach,
        Hold,
        Retreat,
        Jab,
        Sweep,
        JumpIn
    };

    struct Seen
    {
        float x = 0.0f;
        bool airborne = false;
        bool attacking = false;
        bool crouching = false;
    };

    void choosePlan(float distance, bool mayAttack);
    float roll(); // From 0 to 1

    AiTier mTier;
    unsigned mRng;
    std::deque<Seen> mSeen;
    Plan mPlan = Plan::Approach;
    int mPlanFrames = 0;
    bool mSawAttack = false;
    bool mGuarding = false;
    bool mSawJump = false;
    bool mAntiAir = false;
    bool mKicked = false;
    bool mHadTurn = false;
    bool mFirstThought = true;
};
