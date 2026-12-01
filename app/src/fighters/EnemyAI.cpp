#include "EnemyAI.h"

#include <cmath>

#include "../combat/Arena.h"

namespace
{
    const float kJabRange = 50.0f; // Centre to centre, where the jab still reaches
    const float kSweepRange = 62.0f;
    const float kAntiAirRange = 56.0f;
    const float kJumpInMin = 80.0f;
    const float kJumpInMax = 140.0f;
    const float kWaitNear = 95.0f; // Enemies without the turn keep between these distances
    const float kWaitFar = 125.0f;
    const int kKickAfter = 12; // Frames into a jump-in before kicking

    InputFrame press(int direction, Button button)
    {
        InputFrame input;
        input.direction = direction;
        input.held = maskOf(button);
        input.pressed = maskOf(button);
        return input;
    }

    InputFrame hold(int direction)
    {
        InputFrame input;
        input.direction = direction;
        return input;
    }
}

EnemyAI::EnemyAI(AiTier tier, unsigned seed) : mTier(tier), mRng(seed == 0 ? 0x9E3779B9u : seed)
{
}

float EnemyAI::roll()
{
    mRng ^= mRng << 13;
    mRng ^= mRng >> 17;
    mRng ^= mRng << 5;
    return (float)(mRng % 10000u) / 10000.0f;
}

InputFrame EnemyAI::think(const Arena& arena, int self, bool mayAttack)
{
    int targetSlot = arena.findTarget(self);
    if (targetSlot < 0)
    {
        return InputFrame{};
    }
    const Fighter& me = arena.getFighter(self);
    const Fighter& target = arena.getFighter(targetSlot);

    // It acts on what its target was doing a reaction time ago
    mSeen.push_back(Seen{ target.getX(), target.isAirborne(), target.isThreatening(), target.getStance() == Stance::Crouching });
    while ((int)mSeen.size() > mTier.reaction + 1)
    {
        mSeen.pop_front();
    }
    const Seen& seen = mSeen.front();

    bool targetRight = seen.x >= me.getX();
    int forward = targetRight ? 6 : 4;
    int back = targetRight ? 4 : 6;
    int upForward = targetRight ? 9 : 7;
    int downBack = targetRight ? 1 : 3;
    float distance = std::fabs(seen.x - me.getX());
    ++mPlanFrames;

    if (seen.attacking && !mSawAttack)
    {
        mGuarding = roll() < mTier.blockChance;
    }
    mSawAttack = seen.attacking;
    if (!seen.attacking)
    {
        mGuarding = false;
    }
    if (mGuarding)
    {
        return hold(seen.crouching ? downBack : back);
    }

    if (seen.airborne && !mSawJump)
    {
        mAntiAir = roll() < mTier.antiAirChance;
    }
    mSawJump = seen.airborne;
    if (!seen.airborne)
    {
        mAntiAir = false;
    }
    if (mAntiAir && std::fabs(target.getX() - me.getX()) < kAntiAirRange)
    {
        mAntiAir = false;
        return press(5, Button::LS);
    }

    bool turnChanged = mayAttack != mHadTurn;
    mHadTurn = mayAttack;
    if (mFirstThought || turnChanged || mPlanFrames >= mTier.decisionFrames || (mPlan == Plan::Approach && distance <= kJabRange && mayAttack))
    {
        mFirstThought = false;
        choosePlan(distance, mayAttack);
    }

    switch (mPlan)
    {
    case Plan::Approach:
        return hold(forward);
    case Plan::Retreat:
        return hold(back);
    case Plan::Hold:
        return hold(5);
    case Plan::Jab:
        mPlan = Plan::Hold;
        return press(5, Button::LS);
    case Plan::Sweep:
        mPlan = Plan::Hold;
        return press(2, Button::MF);
    case Plan::JumpIn:
        if (mPlanFrames <= 1)
        {
            return hold(upForward);
        }
        if (!mKicked && me.isAirborne() && mPlanFrames >= kKickAfter)
        {
            mKicked = true;
            return press(5, Button::HF);
        }
        return hold(5);
    }
    return InputFrame{};
}

void EnemyAI::choosePlan(float distance, bool mayAttack)
{
    mPlanFrames = 0;
    mKicked = false;
    if (!mayAttack)
    {
        if (distance < kWaitNear)
        {
            mPlan = Plan::Retreat;
        }
        else if (distance > kWaitFar)
        {
            mPlan = Plan::Approach;
        }
        else
        {
            mPlan = Plan::Hold;
        }
        return;
    }

    if (distance > kJumpInMin && distance < kJumpInMax && roll() < mTier.aggression * 0.3f)
    {
        mPlan = Plan::JumpIn;
        return;
    }
    if (distance <= kSweepRange && roll() < mTier.aggression)
    {
        mPlan = distance <= kJabRange && roll() < 0.7f ? Plan::Jab : Plan::Sweep;
        return;
    }
    if (distance <= kJabRange)
    {
        mPlan = roll() < 0.5f ? Plan::Hold : Plan::Retreat;
        return;
    }
    mPlan = Plan::Approach;
}
