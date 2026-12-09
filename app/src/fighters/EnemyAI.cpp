#include "EnemyAI.h"

#include <algorithm>
#include <cmath>

#include "../combat/Arena.h"

namespace
{
    const float kAntiAirRange = 56.0f;
    const float kWaryShare = 0.5f; // How often, against its block chance, it guards ahead of time up close
    const int kAttackAfterTakeoff = 9; // Frames into a jump before a jump attack comes out
    const int kChargeFrames = 44; // Long enough for any charge input
    const float kDashDistance = 60.0f; // How much further than its spacing a target must be before it dashes in

    InputFrame hold(int direction)
    {
        InputFrame input;
        input.direction = direction;
        return input;
    }

    InputFrame press(int direction, ButtonMask buttons)
    {
        InputFrame input;
        input.direction = direction;
        input.held = buttons;
        input.pressed = buttons;
        return input;
    }

    // A forward-relative direction turned into the one to hold for a fighter facing this way
    int absolute(int relative, int facing)
    {
        if (facing >= 0)
        {
            return relative;
        }
        int column = (relative - 1) % 3;
        return relative - column + (2 - column);
    }

    bool endsWith(const std::string& text, const std::string& suffix)
    {
        return text.size() >= suffix.size() && text.compare(text.size() - suffix.size(), suffix.size(), suffix) == 0;
    }

    bool isFree(const Fighter& fighter)
    {
        FighterState state = fighter.getState();
        return state == FighterState::Idle || state == FighterState::Walk || state == FighterState::Crouch;
    }

    bool startsWith(const std::string& text, const char* prefix)
    {
        return text.rfind(prefix, 0) == 0;
    }

    ButtonMask buttonFromName(const std::string& name)
    {
        const char* const suffixes[6] = { "_ls", "_ms", "_hs", "_lf", "_mf", "_hf" };
        const Button buttons[6] = { Button::LS, Button::MS, Button::HS, Button::LF, Button::MF, Button::HF };
        for (int index = 0; index < 6; ++index)
        {
            if (endsWith(name, suffixes[index]))
            {
                return maskOf(buttons[index]);
            }
        }
        return 0;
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
        mScript.clear();
        return InputFrame{};
    }
    const Fighter& me = arena.getFighter(self);
    const Fighter& target = arena.getFighter(targetSlot);
    const AiProfile& profile = me.getData().ai;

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
        mScript.clear();
        return hold(seen.crouching ? downBack : back);
    }

    if (seen.airborne && !mSawJump)
    {
        mAntiAir = !profile.antiAir.empty() && roll() < mTier.antiAirChance;
    }
    mSawJump = seen.airborne;
    if (!seen.airborne)
    {
        mAntiAir = false;
    }
    if (mAntiAir && mScript.empty() && std::fabs(target.getX() - me.getX()) < kAntiAirRange)
    {
        mAntiAir = false;
        queueMove(me, profile.antiAir);
    }

    // An opponent stuck in the recovery of a move gets punished, if the punish comes out in time
    const MoveData* pTargetMove = target.getCurrentMove();
    bool recovering = pTargetMove != nullptr && target.getMoveFrame() > pTargetMove->lastActive() && !target.isAirborne();
    if (!recovering)
    {
        mLastPunished = nullptr;
    }
    else if (mayAttack && mScript.empty() && isFree(me) && pTargetMove != mLastPunished && !profile.punish.empty())
    {
        mLastPunished = pTargetMove;
        const MoveData* pPunish = me.getData().findMove(profile.punish);
        int left = pTargetMove->totalFrames() - target.getMoveFrame();
        float now = std::fabs(target.getX() - me.getX());
        if (pPunish != nullptr && left > pPunish->startup && now >= profile.punishNear && now <= profile.punishFar &&
            roll() < mTier.punishChance)
        {
            queueMove(me, profile.punish);
        }
    }

    bool turnChanged = mayAttack != mHadTurn;
    mHadTurn = mayAttack;
    if (mScript.empty())
    {
        bool arrived = mPlan == Plan::Approach && mayAttack && distance <= profile.spacingFar;
        if (mFirstThought || turnChanged || mPlanFrames >= mTier.decisionFrames || arrived)
        {
            mFirstThought = false;
            choosePlan(me, distance, mayAttack);
        }
    }
    if (!mScript.empty())
    {
        InputFrame input = mScript.front();
        mScript.pop_front();
        return input;
    }

    switch (mPlan)
    {
    case Plan::Approach:
        return hold(forward);
    case Plan::Retreat:
        return hold(back);
    case Plan::Guard:
        return hold(mGuardLow ? downBack : back);
    case Plan::Hold:
        return hold(5);
    }
    return InputFrame{};
}

void EnemyAI::choosePlan(const Fighter& me, float distance, bool mayAttack)
{
    const AiProfile& profile = me.getData().ai;
    mPlanFrames = 0;
    if (!mayAttack)
    {
        if (distance < profile.waitNear)
        {
            mPlan = Plan::Retreat;
        }
        else if (distance > profile.waitFar)
        {
            mPlan = Plan::Approach;
        }
        else
        {
            mPlan = Plan::Hold;
        }
        return;
    }

    if (distance <= profile.spacingFar && roll() < mTier.blockChance * kWaryShare)
    {
        mPlan = Plan::Guard;
        mGuardLow = roll() < 0.5f;
        return;
    }

    if (profile.hopChance > 0.0f && roll() < profile.hopChance)
    {
        mPlan = Plan::Hold;
        queueHop(me, distance > profile.spacingFar || roll() < 0.5f);
        return;
    }

    // Picks among the attacks that reach, by weight, as often as the tier's aggression allows
    float total = 0.0f;
    float strongest = 0.0f;
    for (const AiAttack& attack : profile.attacks)
    {
        if (distance >= attack.minRange && distance <= attack.maxRange && canUse(me, attack.move))
        {
            total += attack.weight;
            strongest = std::max(strongest, attack.weight);
        }
    }
    if (total > 0.0f && roll() < mTier.aggression * std::min(1.0f, strongest))
    {
        float pick = roll() * total;
        for (const AiAttack& attack : profile.attacks)
        {
            if (distance < attack.minRange || distance > attack.maxRange || !canUse(me, attack.move))
            {
                continue;
            }
            pick -= attack.weight;
            if (pick <= 0.0f)
            {
                mPlan = Plan::Hold;
                queueMove(me, attack.move);
                return;
            }
        }
    }

    if (distance < profile.spacingNear)
    {
        mPlan = Plan::Retreat;
    }
    else if (distance > profile.spacingFar)
    {
        mPlan = Plan::Approach;
        if (distance > profile.spacingFar + kDashDistance && profile.dashChance > 0.0f && roll() < profile.dashChance)
        {
            queueDash(me);
        }
    }
    else
    {
        mPlan = roll() < 0.25f ? Plan::Retreat : Plan::Hold;
    }
}

bool EnemyAI::canUse(const Fighter& me, const std::string& moveName) const
{
    const MoveData* pMove = me.getData().findMove(moveName);
    if (pMove == nullptr || pMove->meterCost > me.getMeter())
    {
        return false;
    }
    return pMove->projectile.spawnFrame == 0 || !me.isProjectileActive();
}

void EnemyAI::queueDash(const Fighter& me)
{
    // Tap forward twice, coming back to neutral between
    int forward = absolute(6, me.getFacing());
    mScript.push_back(hold(forward));
    mScript.push_back(hold(5));
    mScript.push_back(hold(forward));
    mScript.push_back(hold(forward));
}

void EnemyAI::queueMove(const Fighter& me, const std::string& moveName)
{
    scriptMove(me, moveName, mScript);
}

void scriptMove(const Fighter& me, const std::string& moveName, std::deque<InputFrame>& script)
{
    const MoveData* pMove = me.getData().findMove(moveName);
    if (pMove == nullptr)
    {
        return;
    }
    int facing = me.getFacing();
    if (pMove->hasCommand())
    {
        // Each step of the motion held for two frames, with the button on the last
        const Command& command = pMove->command;
        if (command.isCharge())
        {
            for (int frame = 0; frame < kChargeFrames; ++frame)
            {
                script.push_back(hold(absolute(command.chargeDirection, facing)));
            }
        }
        ButtonMask button = command.buttons & (ButtonMask)(~command.buttons + 1); // The first button it accepts
        for (size_t step = 0; step < command.motion.size(); ++step)
        {
            int direction = absolute(command.motion[step], facing);
            bool last = step + 1 == command.motion.size();
            script.push_back(hold(direction));
            script.push_back(last ? press(direction, button) : hold(direction));
        }
        return;
    }
    if (pMove->kind == MoveKind::Throw)
    {
        script.push_back(press(5, maskOf(Button::LS) | maskOf(Button::LF)));
        return;
    }
    ButtonMask button = buttonFromName(moveName);
    if (button == 0)
    {
        return;
    }
    if (startsWith(moveName, "jump_"))
    {
        for (int frame = 0; frame <= me.getData().prejump; ++frame)
        {
            script.push_back(hold(absolute(9, facing)));
        }
        for (int frame = 0; frame < kAttackAfterTakeoff; ++frame)
        {
            script.push_back(hold(5));
        }
        script.push_back(press(5, button));
        return;
    }
    script.push_back(press(startsWith(moveName, "crouch_") ? 2 : 5, button));
}

void EnemyAI::queueHop(const Fighter& me, bool forward)
{
    int direction = absolute(forward ? 9 : 7, me.getFacing());
    for (int frame = 0; frame <= me.getData().prejump; ++frame)
    {
        mScript.push_back(hold(direction));
    }
}
