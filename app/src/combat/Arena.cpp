#include "Arena.h"

#include <algorithm>
#include <cmath>

// Separate from the defaulted form because GCC can't use Settings' defaults inside Arena's own declaration
Arena::Arena(const CharacterData& first, const CharacterData& second) : Arena(first, second, Settings{})
{
}

Arena::Arena(const CharacterData& first, const CharacterData& second, Settings settings)
    : mSettings(settings), mFighters{ Fighter(first, 0.0f, 1), Fighter(second, 0.0f, -1) }
{
    reset();
}

void Arena::reset()
{
    float center = mSettings.stageWidth / 2;
    mFighters[0].reset(center - mSettings.startGap / 2, 1);
    mFighters[1].reset(center + mSettings.startGap / 2, -1);
    mHitstop = 0;
    mAdvantage = Advantage{};
    mTracking = false;
}

void Arena::tick(const InputFrame& firstInput, const InputFrame& secondInput)
{
    const InputFrame* inputs[2] = { &firstInput, &secondInput };
    if (mHitstop > 0)
    {
        --mHitstop;
        for (int i = 0; i < 2; ++i)
        {
            mFighters[i].bufferDuringHitstop(*inputs[i]);
        }
        return;
    }

    std::array<float, 2> before = { mFighters[0].getX(), mFighters[1].getX() };
    OpponentView views[2];
    for (int i = 0; i < 2; ++i)
    {
        const Fighter& other = mFighters[1 - i];
        views[i] = OpponentView{ other.getX(), other.isThreatening() };
    }
    for (int i = 0; i < 2; ++i)
    {
        mFighters[i].update(*inputs[i], views[i]);
    }

    clampToStage();
    separatePushboxes();
    limitSeparation(before);
    trackAdvantage();
    resolveHits();
}

void Arena::clampToStage()
{
    for (int i = 0; i < 2; ++i)
    {
        Fighter& fighter = mFighters[i];
        Fighter& other = mFighters[1 - i];
        float half = fighter.getData().pushboxWidth / 2;
        float x = std::clamp(fighter.getX(), half, mSettings.stageWidth - half);
        float delta = x - fighter.getX();
        fighter.setX(x);

        // Pushback against the wall moves the attacker back instead, so pressure can't go on forever
        if (delta != 0.0f && fighter.getLastSlide() != 0.0f && !other.isAirborne())
        {
            other.setX(other.getX() + delta);
        }
    }
}

void Arena::separatePushboxes()
{
    Rect a = mFighters[0].getPushbox();
    Rect b = mFighters[1].getPushbox();
    if (!overlaps(a, b))
    {
        return;
    }

    float x0 = mFighters[0].getX();
    float x1 = mFighters[1].getX();
    int leftIndex = 0;
    if (x0 > x1 || (x0 == x1 && mFighters[0].getFacing() < 0))
    {
        leftIndex = 1;
    }
    Fighter& left = mFighters[leftIndex];
    Fighter& right = mFighters[1 - leftIndex];

    float overlap = std::min(a.right, b.right) - std::max(a.left, b.left);
    float leftShift = overlap / 2;
    float rightShift = overlap / 2;

    float leftRoom = std::max(0.0f, left.getX() - left.getData().pushboxWidth / 2);
    if (leftShift > leftRoom)
    {
        rightShift += leftShift - leftRoom;
        leftShift = leftRoom;
    }
    float rightRoom = std::max(0.0f, mSettings.stageWidth - right.getData().pushboxWidth / 2 - right.getX());
    if (rightShift > rightRoom)
    {
        leftShift += rightShift - rightRoom;
        rightShift = rightRoom;
    }
    left.setX(left.getX() - leftShift);
    right.setX(right.getX() + rightShift);
}

void Arena::limitSeparation(const std::array<float, 2>& before)
{
    float excess = std::fabs(mFighters[0].getX() - mFighters[1].getX()) - mSettings.maxSeparation;
    for (int i = 0; i < 2 && excess > 0.0f; ++i)
    {
        Fighter& fighter = mFighters[i];
        float side = fighter.getX() >= mFighters[1 - i].getX() ? 1.0f : -1.0f;
        float away = (fighter.getX() - before[i]) * side;
        if (away > 0.0f)
        {
            float pull = std::min(excess, away);
            fighter.setX(fighter.getX() - side * pull);
            excess -= pull;
        }
    }
}

Arena::HitEvent Arena::findHit(int attacker) const
{
    const Fighter& striker = mFighters[attacker];
    const Fighter& target = mFighters[1 - attacker];
    const MoveData* pMove = striker.getCurrentMove();
    if (pMove == nullptr)
    {
        return {};
    }

    std::vector<Rect> hurtboxes = target.getHurtboxes();
    for (const Rect& hit : striker.getHitboxes())
    {
        for (const Rect& hurt : hurtboxes)
        {
            if (overlaps(hit, hurt))
            {
                return HitEvent{ pMove, target.canBlock(pMove->guard) };
            }
        }
    }
    return {};
}

void Arena::resolveHits()
{
    // Both checks happen before either is applied, so two attacks landing on the same step trade
    HitEvent hits[2] = { findHit(0), findHit(1) };
    int hitstop = 0;
    for (int attacker = 0; attacker < 2; ++attacker)
    {
        const HitEvent& hit = hits[attacker];
        if (hit.pMove == nullptr)
        {
            continue;
        }
        mFighters[attacker].onAttackConnected();
        mFighters[1 - attacker].receiveHit(*hit.pMove, mFighters[attacker].getFacing(), hit.blocked);
        hitstop = std::max(hitstop, hit.pMove->hitstop);

        mTracking = true;
        mTrackAttacker = attacker;
        mTrackBlocked = hit.blocked;
        mTrackFrames = 0;
        mAttackerReady = -1;
        mDefenderReady = -1;
    }
    mHitstop = hitstop;
}

void Arena::trackAdvantage()
{
    if (!mTracking)
    {
        return;
    }
    ++mTrackFrames;
    if (mAttackerReady < 0 && mFighters[mTrackAttacker].wasActionableThisStep())
    {
        mAttackerReady = mTrackFrames;
    }
    if (mDefenderReady < 0 && mFighters[1 - mTrackAttacker].wasActionableThisStep())
    {
        mDefenderReady = mTrackFrames;
    }
    if (mAttackerReady >= 0 && mDefenderReady >= 0)
    {
        mAdvantage = Advantage{ true, mTrackBlocked, mDefenderReady - mAttackerReady };
        mTracking = false;
    }
}
