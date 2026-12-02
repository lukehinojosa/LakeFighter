#include "TransectBoss.h"

#include <algorithm>
#include <bitset>
#include <cmath>
#include <utility>
#include <vector>

namespace
{
    const float kHomeInset = 96.0f; // How far in from the screen edge each hand hovers
    const float kEdgeInset = 30.0f; // Smacks land at least this far inside the screen
    const float kSweepStart = 10.0f; // A grab starts this far past the edge of the screen
    const float kSweepEnd = 24.0f; // and stops this far short of the other edge
    const float kEntranceY = 250.0f; // Above the top of the screen
    const int kStaggerDecayDelay = 90; // Frames without a hit before stagger starts draining
    const int kHitFlashFrames = 8;
    const int kBossHitstop = 12;

    void approach(float& value, float target, float step)
    {
        if (value < target)
        {
            value = std::min(target, value + step);
        }
        else
        {
            value = std::max(target, value - step);
        }
    }

    bool isAttacking(HandState state)
    {
        switch (state)
        {
        case HandState::SmackAim:
        case HandState::SmackDrop:
        case HandState::SmackFlat:
        case HandState::GrabLower:
        case HandState::GrabSweep:
        case HandState::Holding:
        case HandState::Open:
        case HandState::Rising:
            return true;
        default:
            return false;
        }
    }
}

TransectBoss::TransectBoss(Arena& arena, int playerSlot, const BossData& data, float left, float right, unsigned seed)
    : mArena(arena), mPlayerSlot(playerSlot), mData(data), mLeft(left), mRight(right), mSeed(seed), mRandom(seed)
{
    start();
}

void TransectBoss::start()
{
    mRandom.seed(mSeed);
    mPhaseStartHealth = mData.health;
    retryPhase();
}

void TransectBoss::retryPhase()
{
    mHealth = mPhaseStartHealth;
    mLastHand = 1;
    mMashCount = 0;
    mRestRolled = false;
    mRest = 0;
    for (int index = 0; index < HAND_COUNT; ++index)
    {
        BossHand& hand = mHands[index];
        hand = BossHand{};
        hand.side = index == 0 ? -1 : 1;
        hand.homeX = index == 0 ? mLeft + kHomeInset : mRight - kHomeInset;
        hand.x = hand.homeX;
        hand.y = kEntranceY; // They reach down into the arena as the fight starts
        enter(hand, HandState::Rising);
    }
}

Fighter& TransectBoss::player()
{
    return mArena.getFighter(mPlayerSlot);
}

float TransectBoss::roll()
{
    return (float)(mRandom() % 10000u) / 10000.0f;
}

void TransectBoss::enter(BossHand& hand, HandState state)
{
    hand.state = state;
    hand.frames = 0;
}

float TransectBoss::clampX(float x) const
{
    return std::clamp(x, mLeft + kEdgeInset, mRight - kEdgeInset);
}

bool TransectBoss::canTouchPlayer() const
{
    const Fighter& target = mArena.getFighter(mPlayerSlot);
    return !target.isDefeated() && !target.isInvulnerable() && !target.isAirborne();
}

float TransectBoss::focusX() const
{
    // The player turns to face the nearest hand still in the fight
    const Fighter& target = mArena.getFighter(mPlayerSlot);
    float best = target.getX() + (float)target.getFacing() * 100.0f;
    float bestGap = 1e9f;
    for (const BossHand& hand : mHands)
    {
        float gap = std::abs(hand.x - target.getX());
        if (hand.state != HandState::Withdrawn && gap > 1.0f && gap < bestGap)
        {
            best = hand.x;
            bestGap = gap;
        }
    }
    return best;
}

int TransectBoss::getHoldingHand() const
{
    for (int index = 0; index < HAND_COUNT; ++index)
    {
        if (mHands[index].state == HandState::Holding)
        {
            return index;
        }
    }
    return -1;
}

float TransectBoss::getEscapeProgress() const
{
    return std::clamp((float)mMashCount / (float)std::max(1, mData.grabEscapePresses), 0.0f, 1.0f);
}

Rect TransectBoss::getHurtbox(int index) const
{
    const BossHand& hand = mHands[index];
    switch (hand.state)
    {
    case HandState::Withdrawn:
        return Rect{};
    case HandState::SmackFlat:
    case HandState::GrabSweep:
    case HandState::Holding:
    case HandState::Open:
    case HandState::Staggered:
        return Rect{ hand.x - FLAT_WIDTH / 2, hand.y, hand.x + FLAT_WIDTH / 2, hand.y + FLAT_HEIGHT };
    default:
        return Rect{ hand.x - HAND_WIDTH / 2, hand.y, hand.x + HAND_WIDTH / 2, hand.y + HAND_HEIGHT };
    }
}

void TransectBoss::startSmack(int index)
{
    BossHand& hand = mHands[index];
    hand.targetX = clampX(player().getX());
    hand.impactDone = false;
    mLastHand = index;
    enter(hand, HandState::SmackAim);
}

void TransectBoss::startGrab(int index)
{
    mLastHand = index;
    enter(mHands[index], HandState::GrabLower);
}

void TransectBoss::tick(const InputFrame& input)
{
    ++mTick;
    int holding = getHoldingHand();
    InputFrame toPlayer = holding >= 0 || player().isDefeated() ? InputFrame{} : input;
    mArena.setFocus(focusX());

    bool frozen = mArena.getHitstop() > 0 || mArena.getSuperFreeze() > 0;
    std::vector<InputFrame> inputs(mArena.getSlotCount());
    inputs[mPlayerSlot] = toPlayer;
    mArena.tick(inputs);
    if (frozen)
    {
        return;
    }

    if (holding >= 0)
    {
        updateHolding(mHands[holding], input);
    }
    for (BossHand& hand : mHands)
    {
        if (hand.hitFlash > 0)
        {
            --hand.hitFlash;
        }
        ++hand.sinceHit;
        if (hand.sinceHit > kStaggerDecayDelay && hand.state != HandState::Staggered)
        {
            hand.stagger = std::max(0, hand.stagger - 1);
        }
        if (hand.state != HandState::Holding)
        {
            updateHand(hand);
        }
    }
    if (!isDefeated() && !player().isDefeated())
    {
        schedule();
    }
    resolvePlayerHits();
}

void TransectBoss::schedule()
{
    bool busy = std::any_of(mHands.begin(), mHands.end(), [](const BossHand& hand) { return isAttacking(hand.state); });
    if (busy)
    {
        mRestRolled = false;
        return;
    }
    if (!mRestRolled)
    {
        mRest = mData.restMin + (int)(mRandom() % (unsigned)std::max(1, mData.restMax - mData.restMin + 1));
        mRestRolled = true;
    }
    if (--mRest > 0)
    {
        return;
    }

    // Usually the other hand goes next
    int other = 1 - mLastHand;
    bool otherReady = mHands[other].state == HandState::Hover;
    bool lastReady = mHands[mLastHand].state == HandState::Hover;
    int index = -1;
    if (otherReady && (!lastReady || roll() < 0.7f))
    {
        index = other;
    }
    else if (lastReady)
    {
        index = mLastHand;
    }
    if (index < 0)
    {
        return;
    }
    if (roll() < mData.grabChance)
    {
        startGrab(index);
    }
    else
    {
        startSmack(index);
    }
}

void TransectBoss::updateHand(BossHand& hand)
{
    ++hand.frames;
    Fighter& target = player();
    float bob = (float)mTick * 0.05f + (float)hand.side;
    switch (hand.state)
    {
    case HandState::Hover:
        approach(hand.x, hand.homeX + std::sin(bob * 0.6f) * 6.0f, 1.5f);
        approach(hand.y, HOVER_Y + std::sin(bob) * 3.0f, 3.0f);
        break;

    case HandState::SmackAim:
        if (hand.frames <= mData.smackTrack)
        {
            hand.targetX = clampX(target.getX());
        }
        approach(hand.x, hand.targetX, 5.0f);
        approach(hand.y, HOVER_Y, 3.0f);
        if (hand.frames >= mData.smackTelegraph)
        {
            hand.x = hand.targetX;
            enter(hand, HandState::SmackDrop);
        }
        break;

    case HandState::SmackDrop:
        hand.y -= 18.0f;
        if (hand.y <= 0.0f)
        {
            hand.y = 0.0f;
            hand.impactDone = false;
            enter(hand, HandState::SmackFlat);
        }
        break;

    case HandState::SmackFlat:
    {
        float reach = mData.smackWidth / 2 + target.getData().pushboxWidth / 2;
        if (!hand.impactDone && hand.frames <= 3 && canTouchPlayer() && std::abs(target.getX() - hand.x) < reach)
        {
            hand.impactDone = true;
            hitPlayer(hand, mData.smackDamage);
        }
        if (hand.frames >= mData.smackFlatFrames)
        {
            enter(hand, HandState::Rising);
        }
        break;
    }

    case HandState::GrabLower:
    {
        float edge = hand.side < 0 ? mLeft - kSweepStart : mRight + kSweepStart;
        approach(hand.x, edge, 8.0f);
        hand.y = HOVER_Y * std::max(0.0f, 1.0f - (float)hand.frames / (float)std::max(1, mData.grabWindup));
        if (hand.frames >= mData.grabWindup)
        {
            hand.x = edge;
            hand.y = 0.0f;
            hand.sweepDirection = -hand.side;
            enter(hand, HandState::GrabSweep);
        }
        break;
    }

    case HandState::GrabSweep:
    {
        hand.x += (float)hand.sweepDirection * mData.grabSpeed;
        float reach = FLAT_WIDTH / 2 + target.getData().pushboxWidth / 2 - 8.0f;
        if (canTouchPlayer() && std::abs(target.getX() - hand.x) < reach)
        {
            target.becomeGrabbed();
            hand.x = target.getX();
            mMashCount = 0;
            mLastDirection = 5;
            enter(hand, HandState::Holding);
            break;
        }
        bool done = hand.sweepDirection > 0 ? hand.x >= mRight - kSweepEnd : hand.x <= mLeft + kSweepEnd;
        if (done)
        {
            enter(hand, HandState::Open);
        }
        break;
    }

    case HandState::Open:
        approach(hand.y, 0.0f, 4.0f);
        if (hand.frames >= mData.grabOpenFrames)
        {
            enter(hand, HandState::Rising);
        }
        break;

    case HandState::Staggered:
        approach(hand.y, 0.0f, 6.0f);
        if (hand.frames >= mData.staggerFrames)
        {
            hand.stagger = 0;
            enter(hand, HandState::Rising);
        }
        break;

    case HandState::Rising:
        approach(hand.y, HOVER_Y, 4.0f);
        approach(hand.x, hand.homeX, 3.0f);
        if (hand.y >= HOVER_Y)
        {
            enter(hand, HandState::Hover);
        }
        break;

    case HandState::Withdrawn:
        approach(hand.y, kEntranceY, 3.0f);
        break;

    case HandState::Holding:
        break;
    }
}

void TransectBoss::updateHolding(BossHand& hand, const InputFrame& input)
{
    ++hand.frames;
    Fighter& target = player();
    hand.x = target.getX();
    mMashCount += (int)std::bitset<16>(input.pressed).count();
    if (input.direction != 5 && input.direction != mLastDirection)
    {
        ++mMashCount; // Rolling the stick counts too
    }
    mLastDirection = input.direction;

    if (hand.frames % 60 == 0)
    {
        target.setHealth(std::max(1, target.getHealth() - mData.grabDamagePerSecond)); // The bag wears the player down but never finishes them
    }
    if (mMashCount >= mData.grabEscapePresses)
    {
        release(hand);
        enter(hand, HandState::Open);
        return;
    }
    if (hand.frames >= mData.grabHoldFrames)
    {
        hitPlayer(hand, mData.grabSlamDamage);
        enter(hand, HandState::Rising);
    }
}

void TransectBoss::release(BossHand&)
{
    Fighter& target = player();
    int toward = target.getX() < (mLeft + mRight) / 2 ? 1 : -1;
    target.breakThrow(toward);
}

void TransectBoss::hitPlayer(BossHand& hand, int damage)
{
    Fighter& target = player();
    HitData hit;
    hit.damage = damage;
    hit.knockdown = true;
    hit.hitstop = kBossHitstop;
    int away = target.getX() >= hand.x ? 1 : -1;
    target.receiveHit(hit, MoveKind::Special, away, false);
    mArena.addHitstop(kBossHitstop);
}

void TransectBoss::resolvePlayerHits()
{
    Fighter& striker = player();
    const MoveData* pMove = striker.getCurrentMove();
    if (pMove != nullptr && pMove->kind != MoveKind::Throw)
    {
        std::vector<std::pair<int, HitData>> struck;
        std::vector<const TimedBox*> boxes = striker.getActiveHitboxes();
        for (int index = 0; index < HAND_COUNT; ++index)
        {
            Rect hurt = getHurtbox(index);
            if (hurt.right <= hurt.left)
            {
                continue;
            }
            for (const TimedBox* pBox : boxes)
            {
                if (overlaps(toWorld(pBox->box, striker.getX(), striker.getY(), striker.getFacing()), hurt))
                {
                    struck.push_back({ index, pBox->hit });
                    break;
                }
            }
        }
        if (!struck.empty())
        {
            striker.onAttackConnected(struck.front().second, false);
            int hitstop = 0;
            for (const auto& entry : struck)
            {
                damageHand(mHands[entry.first], entry.second);
                hitstop = std::max(hitstop, entry.second.hitstop);
            }
            mArena.addHitstop(hitstop);
        }
    }

    const int team = mArena.getTeam(mPlayerSlot);
    for (int index = (int)mArena.getProjectiles().size() - 1; index >= 0; --index)
    {
        const Arena::Projectile& projectile = mArena.getProjectiles()[index];
        if (projectile.team != team)
        {
            continue;
        }
        Rect bounds = projectile.bounds();
        for (int hand = 0; hand < HAND_COUNT; ++hand)
        {
            Rect hurt = getHurtbox(hand);
            if (hurt.right > hurt.left && overlaps(bounds, hurt))
            {
                HitData hit = projectile.hit;
                int owner = projectile.owner;
                mArena.removeProjectile(index);
                if (mArena.isActive(owner))
                {
                    mArena.getFighter(owner).onProjectileConnected(hit, false);
                }
                damageHand(mHands[hand], hit);
                mArena.addHitstop(hit.hitstop);
                break;
            }
        }
    }
}

void TransectBoss::damageHand(BossHand& hand, const HitData& hit)
{
    if (isDefeated())
    {
        return;
    }
    mHealth = std::max(0, mHealth - hit.damage);
    hand.stagger = std::min(mData.staggerMax, hand.stagger + hit.damage);
    hand.sinceHit = 0;
    hand.hitFlash = kHitFlashFrames;
    ++mHitEvents;

    if (isDefeated())
    {
        for (BossHand& each : mHands)
        {
            if (each.state == HandState::Holding)
            {
                release(each);
            }
            enter(each, HandState::Withdrawn);
        }
        return;
    }
    if (hand.state == HandState::GrabSweep && hit.knockdown)
    {
        enter(hand, HandState::Open); // Knocked aside before it closes
    }
    if (hand.stagger >= mData.staggerMax && hand.state != HandState::Staggered)
    {
        if (hand.state == HandState::Holding)
        {
            release(hand);
        }
        enter(hand, HandState::Staggered);
    }
}
