#include "SenseiAI.h"

#include <algorithm>
#include <cmath>

#include "../combat/Arena.h"
#include "EnemyAI.h"

namespace
{
    bool isFree(const Fighter& fighter)
    {
        FighterState state = fighter.getState();
        return state == FighterState::Idle || state == FighterState::Walk || state == FighterState::Crouch;
    }

    InputFrame hold(int direction)
    {
        InputFrame input;
        input.direction = direction;
        return input;
    }
}

SenseiAI::SenseiAI(unsigned seed) : mSeed(seed == 0 ? 0x2545F491u : seed), mRng(mSeed)
{
}

void SenseiAI::setChoices(std::vector<std::vector<std::string>> choices)
{
    mChoices = std::move(choices);
    mChoices.erase(std::remove_if(mChoices.begin(), mChoices.end(), [](const std::vector<std::string>& choice) { return choice.empty(); }), mChoices.end());
    mNext = 0;
    mPending.clear();
}

void SenseiAI::reset()
{
    mRng = mSeed;
    mSeen.clear();
    mScript.clear();
    mShowing.clear();
    mPending.clear();
    mWait = mInterval / 2;
    mApproach = 0;
    mStepBack = 0;
    mNext = 0;
    mSawAttack = false;
    mGuarding = false;
}

float SenseiAI::roll()
{
    mRng ^= mRng << 13;
    mRng ^= mRng >> 17;
    mRng ^= mRng << 5;
    return (float)(mRng % 10000u) / 10000.0f;
}

float SenseiAI::reachFor(const Fighter& me, const std::string& moveName) const
{
    const MoveData* pMove = me.getData().findMove(moveName);
    if (pMove == nullptr || pMove->projectile.spawnFrame > 0 || pMove->kind == MoveKind::Super || !pMove->motion.empty() || pMove->launch.frame > 0)
    {
        return 1.0e6f; // Moves that travel or fly can be shown from anywhere
    }
    float reach = 0.0f;
    for (const TimedBox& hitbox : pMove->hitboxes)
    {
        reach = std::max(reach, hitbox.box.x + hitbox.box.w);
    }
    if (moveName.rfind("jump_", 0) == 0)
    {
        return reach + 70.0f; // The jump forward closes the rest
    }
    return reach + 16.0f; // Its student's body reaches partway back toward it
}

InputFrame SenseiAI::think(const Arena& arena, int self)
{
    int targetSlot = arena.findTarget(self);
    if (targetSlot < 0)
    {
        mScript.clear();
        return InputFrame{};
    }
    const Fighter& me = arena.getFighter(self);
    const Fighter& target = arena.getFighter(targetSlot);

    Seen now;
    now.attacking = arena.isThreatened(self); // Projectiles on their way count too
    const MoveData* pMove = target.getCurrentMove();
    if (pMove != nullptr)
    {
        now.guard = pMove->guard == Guard::Low ? 1 : (pMove->guard == Guard::High ? 2 : 0);
    }
    mSeen.push_back(now);
    while ((int)mSeen.size() > REACTION + 1)
    {
        mSeen.pop_front();
    }
    const Seen& seen = mSeen.front();

    if (!mScript.empty())
    {
        InputFrame input = mScript.front();
        mScript.pop_front();
        return input;
    }
    if (me.getCurrentMove() == nullptr)
    {
        if (!mShowing.empty() && mPending.empty())
        {
            mStepBack = STEP_BACK;
        }
        mShowing = mPending;
    }

    bool targetRight = target.getX() >= me.getX();
    int forward = targetRight ? 6 : 4;
    int back = targetRight ? 4 : 6;

    if (seen.attacking && !mSawAttack)
    {
        mGuarding = roll() < BLOCK_CHANCE;
        bool right = roll() < RIGHT_HEIGHT;
        bool low = seen.guard == 1 || (seen.guard == 0 && roll() < 0.3f);
        mGuardLow = right ? low : !low;
        if (right && seen.guard == 2)
        {
            mGuardLow = false;
        }
    }
    mSawAttack = seen.attacking;
    if (!seen.attacking)
    {
        mGuarding = false;
    }
    if (mGuarding)
    {
        return hold(mGuardLow ? back - 3 : back);
    }
    if (!isFree(me))
    {
        return hold(5);
    }

    if (mPending.empty() && !mChoices.empty())
    {
        --mWait;
        if (mWait <= 0)
        {
            const std::vector<std::string>& choice = mChoices[mNext % mChoices.size()];
            mNext = (mNext + 1) % (int)mChoices.size();
            mPending = choice[std::min(choice.size() - 1, (size_t)(roll() * choice.size()))];
            mShowing = mPending;
            mApproach = 0;
        }
    }
    if (mPending.empty())
    {
        float gap = std::fabs(target.getX() - me.getX());
        if (mStepBack > 0)
        {
            --mStepBack;
            return hold(gap < HOME_DISTANCE ? back : 5);
        }
        return hold(5);
    }

    const MoveData* pPending = me.getData().findMove(mPending);
    if (pPending == nullptr)
    {
        mPending.clear();
        return hold(5);
    }
    if (pPending->projectile.spawnFrame > 0 && me.isProjectileActive())
    {
        return hold(5); // One projectile at a time
    }
    float distance = std::fabs(target.getX() - me.getX());
    if (distance > reachFor(me, mPending) && mApproach < MAX_APPROACH && !target.isAirborne())
    {
        ++mApproach;
        return hold(forward);
    }
    scriptMove(me, mPending, mScript);
    mPending.clear();
    mWait = mInterval;
    if (mScript.empty())
    {
        return hold(5);
    }
    InputFrame input = mScript.front();
    mScript.pop_front();
    return input;
}
