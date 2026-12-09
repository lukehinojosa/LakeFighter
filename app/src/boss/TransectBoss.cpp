#include "TransectBoss.h"

#include <algorithm>
#include <bitset>
#include <cmath>
#include <utility>
#include <vector>

namespace
{
    // A sine worked out with plain arithmetic, so every machine in an online game gets the same answer
    float steadySin(float x)
    {
        const float pi = 3.14159265f;
        float turns = std::floor(x / (2.0f * pi) + 0.5f);
        float r = x - turns * 2.0f * pi;
        if (r > pi / 2.0f)
        {
            r = pi - r;
        }
        else if (r < -pi / 2.0f)
        {
            r = -pi - r;
        }
        float r2 = r * r;
        return r * (1.0f - r2 / 6.0f * (1.0f - r2 / 20.0f * (1.0f - r2 / 42.0f)));
    }

    const float kHomeInset = 96.0f; // How far in from the screen edge each hand hovers
    const float kEdgeInset = 30.0f; // Smacks land at least this far inside the screen
    const float kSweepStart = 10.0f; // A grab starts this far past the edge of the screen
    const float kSweepEnd = 24.0f; // and stops this far short of the other edge
    const float kEntranceY = 250.0f; // Above the top of the screen
    const int kStaggerDecayDelay = 90; // Frames without a hit before stagger starts draining
    const int kHitFlashFrames = 8;
    const int kBossHitstop = 12;
    const float kPhase2Spread = 100.0f; // How far each hand hovers from the researcher in phase 2
    const float kSwipeStart = 40.0f; // A swipe starts this far past the edge of the screen
    const float kSwipeStop = 40.0f; // and overshoots to this far inside the other edge
    const float kWadeSpeed = 0.5f; // How fast the researcher wades to a new spot
    const float kQuadratInset = 100.0f; // Quadrats land well inside the screen, leaving room to stand either side
    const float kQuadratDropY = 220.0f;
    const float kQuadratHangY = 110.0f; // Lowered on its line to here while its shadow warns, then let go
    const float kQuadratFallSpeed = 7.0f;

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
        case HandState::SwipeWindup:
        case HandState::SwipeAcross:
        case HandState::SwipePause:
        case HandState::SwipeLeave:
            return true;
        default:
            return false;
        }
    }

    // What the player hit, in words for the play log
    std::string handPartName(HandState state)
    {
        switch (state)
        {
        case HandState::SmackFlat:
            return "flat hand";
        case HandState::Open:
            return "open hand";
        case HandState::Staggered:
            return "dazed hand";
        case HandState::SwipeAcross:
            return "Ruggles running";
        case HandState::SwipePause:
            return "Ruggles digging";
        default:
            return "hand";
        }
    }
}

TransectBoss::TransectBoss(Arena& arena, int playerSlot, const BossData& data, float left, float right, unsigned seed)
    : TransectBoss(arena, std::vector<int>{ playerSlot }, data, left, right, seed)
{
}

TransectBoss::TransectBoss(Arena& arena, std::vector<int> playerSlots, const BossData& data, float left, float right, unsigned seed)
    : mpArena(&arena), mPlayers(std::move(playerSlots)), mPlayerSlot(mPlayers.front()), mData(data), mLeft(left), mRight(right), mSeed(seed),
      mRandom(seed == 0 ? 0x6C078965u : seed)
{
    start();
}

void TransectBoss::retarget(float x)
{
    float bestGap = 1e9f;
    for (int slot : mPlayers)
    {
        const Fighter& fighter = mpArena->getFighter(slot);
        float gap = std::abs(fighter.getX() - x);
        if (!fighter.isDefeated() && gap < bestGap)
        {
            mPlayerSlot = slot;
            bestGap = gap;
        }
    }
}

bool TransectBoss::anyStanding() const
{
    for (int slot : mPlayers)
    {
        if (!mpArena->getFighter(slot).isDefeated())
        {
            return true;
        }
    }
    return false;
}

void TransectBoss::start()
{
    mRandom = mSeed == 0 ? 0x6C078965u : mSeed;
    mPhase = 1;
    mPhaseStartHealth = mData.health;
    retryPhase();
    mWade = std::max(0, mData.wadeFrames);
    if (mWade > 0)
    {
        for (BossHand& hand : mHands)
        {
            enter(hand, HandState::Withdrawn); // They wait in the water until he reaches the shore
        }
    }
}

float TransectBoss::getResearcherDistance() const
{
    if (isDefeated())
    {
        return std::clamp((float)(mDefeatFrames - LEAVE_DELAY) / (float)LEAVE_FRAMES, 0.0f, 1.0f);
    }
    return mData.wadeFrames > 0 ? (float)mWade / (float)mData.wadeFrames : 0.0f;
}

bool TransectBoss::isResearcherLeaving() const
{
    return isDefeated() && mDefeatFrames > LEAVE_DELAY;
}

void TransectBoss::retryPhase()
{
    mHealth = mPhaseStartHealth;
    mLastHand = 1;
    mMashCount = 0;
    mHeldSlot = -1;
    mRestRolled = false;
    mRest = 0;
    mPhaseTicks = 0;
    mTransition = 0;
    mQuadrat = Quadrat{};
    mQuadratRolled = false;
    mClipboard = Clipboard{};
    mShake = 0;
    for (int index = 0; index < HAND_COUNT; ++index)
    {
        mHands[index] = BossHand{};
        mHands[index].side = index == 0 ? -1 : 1;
    }
    mWade = 0;
    mDefeatFrames = 0;
    setHomes();
    mResearcherX = (mHands[0].homeX + mHands[1].homeX) / 2;
    for (BossHand& hand : mHands)
    {
        hand.x = hand.homeX;
        hand.y = kEntranceY; // They reach down into the arena as the fight starts
        enter(hand, HandState::Rising);
    }
}

void TransectBoss::setHomes()
{
    for (BossHand& hand : mHands)
    {
        if (mPhase == 1)
        {
            hand.homeX = hand.side < 0 ? mLeft + kHomeInset : mRight - kHomeInset;
        }
        else
        {
            hand.homeX = mPhase2Centre + (float)hand.side * kPhase2Spread;
        }
    }
}

void TransectBoss::startPhaseTwo()
{
    mPhase = 2;
    mPhaseTicks = 0;
    mPhaseStartHealth = std::min(mData.health, (int)std::ceil((float)mData.health * mData.phase2At));
    mTransition = std::max(1, mData.phase2TransitionFrames);
    mRestRolled = false;
    mQuadratRolled = false;
    shake(mTransition, 3.0f);

    // The researcher wades over to one side
    float middle = (mLeft + mRight) / 2;
    mPhase2Centre = middle + (roll() < 0.5f ? -40.0f : 40.0f);
    for (BossHand& hand : mHands)
    {
        if (hand.state == HandState::Holding)
        {
            release(hand);
        }
        hand.stagger = 0;
        enter(hand, HandState::Withdrawn);
    }
    setHomes();
}

void TransectBoss::updateTransition()
{
    if (--mTransition > 0)
    {
        return;
    }
    for (BossHand& hand : mHands)
    {
        hand.x = hand.homeX;
        enter(hand, HandState::Rising);
    }
}

void TransectBoss::shake(int frames, float strength)
{
    if (mShake > 0 && mShakeStrength > strength)
    {
        mShake = std::max(mShake, frames); // Keep the stronger shake going
        return;
    }
    mShake = std::max(mShake, frames);
    mShakeStrength = strength;
}

float TransectBoss::getShakeX() const
{
    if (mShake <= 0)
    {
        return 0.0f;
    }
    float amount = mShakeStrength * std::min(1.0f, (float)mShake / 20.0f);
    return amount * std::sin((float)mTick * 1.9f);
}

float TransectBoss::getShakeY() const
{
    if (mShake <= 0)
    {
        return 0.0f;
    }
    float amount = mShakeStrength * std::min(1.0f, (float)mShake / 20.0f);
    return amount * std::cos((float)mTick * 2.7f);
}

int TransectBoss::grabWindup() const
{
    return std::max(1, mPhase == 2 ? mData.phase2GrabWindup : mData.grabWindup);
}

float TransectBoss::grabSpeed() const
{
    return mPhase == 2 ? mData.phase2GrabSpeed : mData.grabSpeed;
}

bool TransectBoss::touchesPlayer(const Rect& area) const
{
    const Fighter& target = mpArena->getFighter(mPlayerSlot);
    if (target.isDefeated())
    {
        return false;
    }
    for (const Rect& hurt : target.getHurtboxes())
    {
        if (overlaps(area, hurt))
        {
            return true;
        }
    }
    return false;
}

float TransectBoss::getPlayerX() const
{
    return mpArena->getFighter(mHeldSlot >= 0 ? mHeldSlot : mPlayerSlot).getX();
}

Fighter& TransectBoss::player()
{
    return mpArena->getFighter(mPlayerSlot);
}

std::uint32_t TransectBoss::nextRandom()
{
    mRandom ^= mRandom << 13;
    mRandom ^= mRandom >> 17;
    mRandom ^= mRandom << 5;
    return mRandom;
}

void TransectBoss::rebind(Arena& arena)
{
    mpArena = &arena;
}

float TransectBoss::roll()
{
    return (float)(nextRandom() % 10000u) / 10000.0f;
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
    const Fighter& target = mpArena->getFighter(mPlayerSlot);
    return !target.isDefeated() && !target.isInvulnerable() && !target.isAirborne();
}

float TransectBoss::focusX() const
{
    // The player turns to face the nearest hand still in the fight
    const Fighter& target = mpArena->getFighter(mPlayerSlot);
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
    case HandState::SwipeWindup:
    case HandState::SwipeLeave:
        return Rect{};
    case HandState::SmackFlat:
    case HandState::GrabSweep:
    case HandState::Holding:
    case HandState::Open:
    case HandState::Staggered:
    case HandState::SwipeAcross:
    case HandState::SwipePause:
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

void TransectBoss::startDoubleGrab()
{
    for (BossHand& hand : mHands)
    {
        enter(hand, HandState::GrabLower);
    }
}

void TransectBoss::startSwipe(int index, bool high)
{
    BossHand& hand = mHands[index];
    hand.swipeHigh = high;
    hand.sweepDirection = -hand.side; // Each hand comes in from its own side
    hand.impactDone = false;
    mLastHand = index;
    enter(hand, HandState::SwipeWindup);
}

void TransectBoss::dropQuadrat(float x)
{
    mQuadrat = Quadrat{};
    mQuadrat.state = QuadratState::Warning;
    mQuadrat.x = std::clamp(x, mLeft + kQuadratInset, mRight - kQuadratInset);
    mQuadrat.y = kQuadratDropY;
}

void TransectBoss::tick(const InputFrame& input)
{
    tick(std::vector<InputFrame>{ input });
}

void TransectBoss::tick(const std::vector<InputFrame>& playerInputs)
{
    ++mTick;
    ++mPhaseTicks;
    if (mShake > 0)
    {
        --mShake;
    }
    int holding = getHoldingHand();
    std::vector<InputFrame> inputs(mpArena->getSlotCount());
    InputFrame heldInput;
    for (int index = 0; index < (int)mPlayers.size(); ++index)
    {
        int slot = mPlayers[index];
        InputFrame input = index < (int)playerInputs.size() ? playerInputs[index] : InputFrame{};
        bool held = holding >= 0 && slot == mHeldSlot;
        if (held)
        {
            heldInput = input;
        }
        inputs[slot] = held || mpArena->getFighter(slot).isDefeated() ? InputFrame{} : input;
        mPlayerSlot = slot;
        mpArena->setFocus(slot, focusX());
    }

    bool frozen = mpArena->getHitstop() > 0 || mpArena->getSuperFreeze() > 0;
    mpArena->tick(inputs);
    if (frozen)
    {
        return;
    }

    if (isDefeated())
    {
        ++mDefeatFrames;
    }
    approach(mResearcherX, (mHands[0].homeX + mHands[1].homeX) / 2, kWadeSpeed);
    if (mWade > 0 && --mWade == 0)
    {
        for (BossHand& hand : mHands)
        {
            hand.x = hand.homeX;
            enter(hand, HandState::Rising);
        }
    }
    if (mTransition > 0)
    {
        updateTransition();
    }
    if (holding >= 0)
    {
        mPlayerSlot = mHeldSlot;
        updateHolding(mHands[holding], heldInput);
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
            retarget(hand.x);
            updateHand(hand);
        }
    }
    updateQuadrat();
    updateClipboard();
    for (int slot : mPlayers)
    {
        mPlayerSlot = slot;
        blockPlayer();
    }
    if (!isDefeated() && anyStanding() && mTransition == 0)
    {
        schedule();
    }
    for (int slot : mPlayers)
    {
        mPlayerSlot = slot;
        resolvePlayerHits();
    }
}

void TransectBoss::updateQuadrat()
{
    Quadrat& quadrat = mQuadrat;
    ++quadrat.frames;
    switch (quadrat.state)
    {
    case QuadratState::None:
        if (mPhase != 2 || mTransition > 0 || isDefeated() || !anyStanding())
        {
            return;
        }
        if (!mQuadratRolled)
        {
            int spread = std::max(1, mData.quadratEveryMax - mData.quadratEveryMin + 1);
            mQuadratTimer = mData.quadratEveryMin + (int)(nextRandom() % (unsigned)spread);
            mQuadratRolled = true;
        }
        if (--mQuadratTimer <= 0)
        {
            retarget(mPlayers.size() > 1 && roll() < 0.5f ? mRight : mLeft); // Either player, at random
            dropQuadrat(player().getX());
        }
        break;

    case QuadratState::Warning:
    {
        float lowered = std::min(1.0f, (float)quadrat.frames / (float)std::max(1, mData.quadratWarn * 2 / 3));
        quadrat.y = kQuadratDropY + (kQuadratHangY - kQuadratDropY) * lowered * (2.0f - lowered);
        if (quadrat.frames >= mData.quadratWarn)
        {
            quadrat.state = QuadratState::Falling;
            quadrat.frames = 0;
        }
        break;
    }

    case QuadratState::Falling:
    {
        quadrat.y -= kQuadratFallSpeed;
        if (quadrat.y > 0.0f)
        {
            break;
        }
        quadrat.y = 0.0f;
        quadrat.state = QuadratState::Down;
        quadrat.frames = 0;
        shake(10, 2.0f);
        Rect footprint{ quadrat.x - QUADRAT_WIDTH / 2, 0.0f, quadrat.x + QUADRAT_WIDTH / 2, QUADRAT_HEIGHT };
        for (int slot : mPlayers)
        {
            mPlayerSlot = slot;
            if (canTouchPlayer() && touchesPlayer(footprint))
            {
                int away = player().getX() >= quadrat.x ? 1 : -1;
                hitPlayer(mHands[0], "quadrat", mData.quadratDamage, away);
            }
        }
        break;
    }

    case QuadratState::Down:
        if (quadrat.frames >= mData.quadratFrames || isDefeated())
        {
            quadrat.state = QuadratState::Lifting;
            quadrat.frames = 0;
        }
        break;

    case QuadratState::Lifting:
        quadrat.y += 4.0f;
        if (quadrat.y >= kQuadratDropY)
        {
            quadrat = Quadrat{};
            mQuadratRolled = false;
        }
        break;
    }
}

void TransectBoss::blockPlayer()
{
    if (mQuadrat.state != QuadratState::Down || getHoldingHand() >= 0)
    {
        return;
    }
    Fighter& target = player();
    float half = QUADRAT_WIDTH / 2 + target.getData().pushboxWidth / 2;
    float gap = target.getX() - mQuadrat.x;
    if (target.getY() >= QUADRAT_HEIGHT || std::abs(gap) >= half)
    {
        return;
    }
    target.setX(mQuadrat.x + (gap < 0.0f ? -half : half)); // Out to whichever side is nearer
}

void TransectBoss::updateClipboard()
{
    Clipboard& clipboard = mClipboard;
    if (!clipboard.active || clipboard.landed)
    {
        return;
    }
    clipboard.fallSpeed += 0.3f;
    clipboard.y -= clipboard.fallSpeed;
    clipboard.angle += 11.0f;
    if (clipboard.y <= 0.0f)
    {
        clipboard.y = 0.0f;
        clipboard.landed = true;
        shake(8, 1.5f);
    }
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
        int restMin = mPhase == 2 ? mData.phase2RestMin : mData.restMin;
        int restMax = mPhase == 2 ? mData.phase2RestMax : mData.restMax;
        mRest = restMin + (int)(nextRandom() % (unsigned)std::max(1, restMax - restMin + 1));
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
    if (mPhase == 2)
    {
        if (roll() < mData.phase2GrabChance)
        {
            if (otherReady && lastReady && roll() < mData.doubleGrabChance)
            {
                startDoubleGrab();
            }
            else
            {
                startGrab(index);
            }
        }
        else
        {
            startSwipe(index, roll() < mData.swipeHighChance);
        }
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
        approach(hand.x, hand.homeX + steadySin(bob * 0.6f) * 6.0f, 1.5f);
        approach(hand.y, HOVER_Y + steadySin(bob) * 3.0f, 3.0f);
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
        bool landed = false;
        for (int slot : mPlayers)
        {
            mPlayerSlot = slot;
            const Fighter& under = player();
            float reach = mData.smackWidth / 2 + under.getData().pushboxWidth / 2;
            if (!hand.impactDone && hand.frames <= 3 && canTouchPlayer() && std::abs(under.getX() - hand.x) < reach)
            {
                landed = true;
                hitPlayer(hand, "smack", mData.smackDamage);
            }
        }
        hand.impactDone = hand.impactDone || landed;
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
        hand.y = HOVER_Y * std::max(0.0f, 1.0f - (float)hand.frames / (float)grabWindup());
        if (hand.frames >= grabWindup())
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
        hand.x += (float)hand.sweepDirection * grabSpeed();
        bool caught = false;
        for (int slot : mPlayers)
        {
            mPlayerSlot = slot;
            Fighter& swept = player();
            float reach = FLAT_WIDTH / 2 + swept.getData().pushboxWidth / 2 - 8.0f;
            if (canTouchPlayer() && getHoldingHand() < 0 && std::abs(swept.getX() - hand.x) < reach)
            {
                swept.becomeGrabbed();
                hand.x = swept.getX();
                mHeldSlot = slot;
                mMashCount = 0;
                mLastDirection = 5;
                ++mGrabsCaught;
                enter(hand, HandState::Holding);
                caught = true;
                break;
            }
        }
        if (caught)
        {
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
        approach(hand.x, hand.homeX, 7.0f);
        if (hand.y >= HOVER_Y)
        {
            enter(hand, HandState::Hover);
        }
        break;

    case HandState::SwipeWindup:
    {
        float edge = hand.side < 0 ? mLeft - kSwipeStart : mRight + kSwipeStart;
        approach(hand.x, edge, 8.0f);
        approach(hand.y, kEntranceY, 8.0f);
        if (hand.frames >= mData.swipeWindup)
        {
            hand.x = edge;
            hand.y = hand.swipeHigh ? SWIPE_HIGH_Y : 0.0f;
            enter(hand, HandState::SwipeAcross);
        }
        break;
    }

    case HandState::SwipeAcross:
    {
        hand.x += (float)hand.sweepDirection * mData.swipeSpeed;
        Rect swipe{ hand.x - FLAT_WIDTH / 2, hand.y, hand.x + FLAT_WIDTH / 2, hand.y + SWIPE_HEIGHT };
        bool struck = false;
        for (int slot : mPlayers)
        {
            mPlayerSlot = slot;
            if (!hand.impactDone && getHoldingHand() < 0 && touchesPlayer(swipe))
            {
                struck = true;
                hitPlayer(hand, hand.swipeHigh ? "Ruggles leaping" : "Ruggles running", mData.swipeDamage, hand.sweepDirection);
            }
        }
        hand.impactDone = hand.impactDone || struck;
        bool done = hand.sweepDirection > 0 ? hand.x >= mRight - kSwipeStop : hand.x <= mLeft + kSwipeStop;
        if (done)
        {
            enter(hand, HandState::SwipePause);
        }
        break;
    }

    case HandState::SwipePause:
        approach(hand.y, 0.0f, 3.0f); // Lands from a leap and digs where he stopped
        if (hand.frames >= mData.swipePauseFrames)
        {
            enter(hand, HandState::SwipeLeave);
        }
        break;

    case HandState::SwipeLeave:
    {
        hand.x += (float)hand.sweepDirection * mData.swipeSpeed;
        bool gone = hand.sweepDirection > 0 ? hand.x >= mRight + kSwipeStart : hand.x <= mLeft - kSwipeStart;
        if (gone)
        {
            // The researcher's hand comes back from above while Ruggles is off chasing something else
            hand.x = hand.homeX;
            hand.y = kEntranceY;
            enter(hand, HandState::Rising);
        }
        break;
    }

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
        ++mGrabsEscaped;
        release(hand);
        enter(hand, HandState::Open);
        return;
    }
    if (hand.frames >= mData.grabHoldFrames)
    {
        hitPlayer(hand, "grab slam", mData.grabSlamDamage);
        enter(hand, HandState::Rising);
    }
}

void TransectBoss::release(BossHand&)
{
    if (mHeldSlot >= 0)
    {
        mPlayerSlot = mHeldSlot;
    }
    mHeldSlot = -1;
    Fighter& target = player();
    int toward = target.getX() < (mLeft + mRight) / 2 ? 1 : -1;
    target.breakThrow(toward);
}

void TransectBoss::hitPlayer(BossHand& hand, const std::string& attack, int damage, int away)
{
    Fighter& target = player();
    HitData hit;
    hit.damage = damage;
    hit.knockdown = true;
    hit.hitstop = kBossHitstop;
    if (away == 0)
    {
        away = target.getX() >= hand.x ? 1 : -1;
    }
    target.receiveHit(hit, MoveKind::Special, away, false);
    mpArena->addContact(Arena::ContactEvent::Kind::Hit, damage);
    mpArena->addHitstop(kBossHitstop);
    Arena::Strike strike;
    strike.target = mPlayerSlot;
    strike.attackerName = "The Transect";
    strike.targetName = target.getData().name;
    strike.source = attack;
    strike.damage = damage;
    mpArena->addStrike(strike);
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
                damageHand(mHands[entry.first], entry.second, pMove->name);
                hitstop = std::max(hitstop, entry.second.hitstop);
            }
            mpArena->addHitstop(hitstop);
        }
    }

    const int team = mpArena->getTeam(mPlayerSlot);
    for (int index = (int)mpArena->getProjectiles().size() - 1; index >= 0; --index)
    {
        const Arena::Projectile& projectile = mpArena->getProjectiles()[index];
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
                std::string move = projectile.pMove != nullptr ? projectile.pMove->name : "projectile";
                mpArena->removeProjectile(index);
                if (mpArena->isActive(owner))
                {
                    mpArena->getFighter(owner).onProjectileConnected(hit, false);
                }
                damageHand(mHands[hand], hit, move);
                mpArena->addHitstop(hit.hitstop);
                break;
            }
        }
    }
}

void TransectBoss::damageHand(BossHand& hand, const HitData& hit, const std::string& move)
{
    if (isDefeated())
    {
        return;
    }
    Arena::Strike strike;
    strike.attacker = mPlayerSlot;
    strike.attackerName = player().getData().name;
    strike.targetName = handPartName(hand.state);
    strike.source = move;
    strike.damage = hit.damage;
    mpArena->addStrike(strike);
    mHealth = std::max(0, mHealth - hit.damage);
    hand.stagger = std::min(mData.staggerMax, hand.stagger + hit.damage);
    hand.sinceHit = 0;
    hand.hitFlash = kHitFlashFrames;
    ++mHitEvents;
    mpArena->addContact(Arena::ContactEvent::Kind::Hit, hit.damage);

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

        // The researcher lets go of the clipboard
        mClipboard = Clipboard{};
        mClipboard.active = true;
        mClipboard.x = std::clamp(hand.x, mLeft + kEdgeInset, mRight - kEdgeInset);
        mClipboard.y = kEntranceY - 30.0f;
        mTransition = 0;
        return;
    }
    if (mPhase == 1 && (float)mHealth <= (float)mData.health * mData.phase2At)
    {
        startPhaseTwo();
        return;
    }
    if (hand.state == HandState::GrabSweep && hit.knockdown)
    {
        enter(hand, HandState::Open); // Knocked aside before it closes
    }
    bool ruggles = hand.state == HandState::SwipeAcross || hand.state == HandState::SwipePause;
    if (ruggles && hand.stagger >= mData.staggerMax)
    {
        enter(hand, HandState::SwipeLeave); // Ruggles runs off rather than lying dazed
        return;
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
