#include "Fighter.h"

#include <algorithm>
#include <cmath>
#include <string>

#include "../input/Direction.h"

namespace
{
    // Strongest first, so pressing two attacks together picks the heavier one
    const Button kAttackPriority[6] = { Button::HS, Button::HF, Button::MS, Button::MF, Button::LS, Button::LF };

    const ButtonMask kAttackMask = maskOf(Button::LS) | maskOf(Button::MS) | maskOf(Button::HS) | maskOf(Button::LF) |
                                   maskOf(Button::MF) | maskOf(Button::HF);

    bool isLight(Button button)
    {
        return button == Button::LS || button == Button::LF;
    }

    bool isLightNormal(const MoveData* pMove)
    {
        const std::string& name = pMove->name;
        bool light = name.size() > 3 && (name.compare(name.size() - 3, 3, "_ls") == 0 || name.compare(name.size() - 3, 3, "_lf") == 0);
        return pMove->kind == MoveKind::Normal && light;
    }

    int commandRank(const MoveData* pMove)
    {
        return pMove->kind == MoveKind::Super ? 0 : 1;
    }

    float easeOut(float progress)
    {
        float clamped = std::clamp(progress, 0.0f, 1.0f);
        return 1.0f - (1.0f - clamped) * (1.0f - clamped);
    }
}

const char* stateName(FighterState state)
{
    switch (state)
    {
    case FighterState::Idle:
        return "Idle";
    case FighterState::Walk:
        return "Walk";
    case FighterState::Crouch:
        return "Crouch";
    case FighterState::PreJump:
        return "PreJump";
    case FighterState::Air:
        return "Air";
    case FighterState::Landing:
        return "Landing";
    case FighterState::Dash:
        return "Dash";
    case FighterState::Attack:
        return "Attack";
    case FighterState::Hitstun:
        return "Hitstun";
    case FighterState::Blockstun:
        return "Blockstun";
    case FighterState::AirHit:
        return "AirHit";
    case FighterState::Knockdown:
        return "Knockdown";
    case FighterState::GetUp:
        return "GetUp";
    case FighterState::Dazed:
        return "Dazed";
    case FighterState::KO:
        return "KO";
    case FighterState::Grabbing:
        return "Grabbing";
    case FighterState::Grabbed:
        return "Grabbed";
    default:
        return "?";
    }
}

std::uint32_t Fighter::checksum() const
{
    state::Hasher hasher;
    const_cast<Fighter*>(this)->visitState(hasher); // The hasher only reads
    return hasher.get();
}

Fighter::Fighter(const CharacterData& data, float x, int facing) : mData(data)
{
    reset(x, facing);
}

void Fighter::reset(float x, int facing)
{
    const char* const stances[3] = { "stand_", "crouch_", "jump_" };
    const char* const buttons[6] = { "ls", "ms", "hs", "lf", "mf", "hf" };
    for (int stance = 0; stance < 3; ++stance)
    {
        for (int button = 0; button < 6; ++button)
        {
            mNormals[stance][button] = mData.findMove(std::string(stances[stance]) + buttons[button]);
        }
    }
    mCommands.clear();
    mThrowMove = nullptr;
    for (const auto& entry : mData.moves)
    {
        const MoveData& move = entry.second;
        if (move.hasCommand() && move.kind != MoveKind::Normal)
        {
            mCommands.push_back(&move); // Specials, supers, and command grabs
        }
        if (move.kind == MoveKind::Throw && !move.hasCommand() && mThrowMove == nullptr)
        {
            mThrowMove = &move;
        }
    }
    std::stable_sort(mCommands.begin(), mCommands.end(), [](const MoveData* a, const MoveData* b) { return commandRank(a) < commandRank(b); });

    mX = x;
    mY = 0.0f;
    mVelX = 0.0f;
    mVelY = 0.0f;
    mFacing = facing >= 0 ? 1 : -1;
    mHealth = mData.health;
    mBufferFrames = 0;
    mDashRequest = 0;
    mDashRequestFrames = 0;
    mPrevRelative = 5;
    mHistory.clear();
    mPendingCommands.clear();
    mCommandFrames = 0;
    mEarlyButtons = 0;
    mThrowFrames = 0;
    mBackThrow = false;
    mMeter = 0;
    mProjectileActive = false;
    mArmorUsed = false;
    mArmorFlash = 0;
    mGrabMove = nullptr;
    mRequests = FighterRequests{};
    returnToNeutral();
}

void Fighter::update(const InputFrame& input, const OpponentView& opponent)
{
    ++mTick;
    ++mStateFrame;
    if (mArmorFlash > 0)
    {
        --mArmorFlash;
    }
    mActionableThisStep = false;
    mGuardPose = false;
    mLastSlide = 0.0f;
    readInput(input);

    switch (mState)
    {
    case FighterState::Idle:
    case FighterState::Walk:
    case FighterState::Crouch:
        actOnGround(opponent);
        break;

    case FighterState::PreJump:
        if (mStateFrame > mData.prejump)
        {
            mVelX = (float)(mFacing * directionX(relativeDirection())) * mData.jumpForwardSpeed;
            mVelY = mData.jumpVelocity;
            mAirAttackUsed = false;
            enter(FighterState::Air);
            stepAirborne();
        }
        break;

    case FighterState::Air:
    {
        if (stepAirborne())
        {
            mLandingFrames = mData.landing;
            enter(FighterState::Landing);
            break;
        }
        Button button = Button::LS;
        if (!mAirAttackUsed && takeBufferedAttack(button))
        {
            mAirAttackUsed = true;
            startNormal(Stance::Airborne, button);
        }
        break;
    }

    case FighterState::Landing:
        if (mStateFrame > mLandingFrames)
        {
            returnToNeutral();
            actOnGround(opponent);
        }
        break;

    case FighterState::Dash:
        if (mStateFrame > dashFrames())
        {
            returnToNeutral();
            actOnGround(opponent);
        }
        else
        {
            updateDash();
        }
        break;

    case FighterState::Attack:
        updateAttack(opponent);
        break;

    case FighterState::Hitstun:
    case FighterState::Blockstun:
        applySlide();
        if (mState == FighterState::Blockstun)
        {
            mCrouching = directionY(relativeDirection()) == -1;
        }
        if (mStun > 0)
        {
            --mStun;
        }
        else
        {
            returnToNeutral();
            actOnGround(opponent);
        }
        break;

    case FighterState::AirHit:
        if (stepAirborne())
        {
            enter(FighterState::Knockdown);
        }
        break;

    case FighterState::Knockdown:
        if (isDefeated())
        {
            enter(mData.dazeWhenDefeated ? FighterState::Dazed : FighterState::KO);
        }
        else if (mStateFrame > mData.knockdownFrames)
        {
            enter(FighterState::GetUp);
        }
        break;

    case FighterState::GetUp:
        if (mStateFrame > mData.getupFrames)
        {
            returnToNeutral();
            actOnGround(opponent);
        }
        break;

    case FighterState::Grabbing:
    case FighterState::Grabbed:
        break; // The arena decides how a throw ends

    case FighterState::Dazed:
    case FighterState::KO:
        break;
    }

    mPrevRelative = relativeDirection();
}

void Fighter::bufferDuringHitstop(const InputFrame& input)
{
    recordInput(input);
}

void Fighter::onAttackConnected(const HitData& hit, bool blocked)
{
    mMoveConnected = true;
    for (const TimedBox* pBox : getActiveHitboxes())
    {
        mGroupsDone |= 1u << pBox->group;
    }
    if (mMove != nullptr && mMove->kind != MoveKind::Super)
    {
        addMeter(blocked ? hit.damage / 4 : hit.damage / 2);
    }
}

void Fighter::onProjectileConnected(const HitData& hit, bool blocked)
{
    addMeter(blocked ? hit.damage / 4 : hit.damage / 2);
}

void Fighter::receiveHit(const HitData& hit, MoveKind kind, int attackerFacing, bool blocked)
{
    bool wasAirborne = isAirborne();
    bool armored = !blocked && kind != MoveKind::Throw && mState == FighterState::Attack && mMove != nullptr && !mArmorUsed &&
                   mMove->armor.covers(mStateFrame);
    if (armored && mHealth > hit.damage)
    {
        // Soaks the hit and carries on with its move
        mArmorUsed = true;
        mArmorFlash = ARMOR_FLASH_FRAMES;
        mHealth -= hit.damage;
        addMeter(hit.damage / 5);
        return;
    }
    mMove = nullptr;
    mLaunched = false;
    mGuardPose = false;
    mPushRemaining = attackerFacing * (blocked ? hit.pushbackBlock : hit.pushbackHit);

    if (blocked)
    {
        // Specials and supers chip away a little health even when blocked
        if (kind == MoveKind::Special || kind == MoveKind::Super)
        {
            mHealth = std::max(std::min(mHealth, 1), mHealth - std::max(1, hit.damage / 6)); // Chip never finishes anyone
        }
        addMeter(hit.damage / 3);
        mCrouching = directionY(relativeDirection()) == -1;
        enter(FighterState::Blockstun);
        mStun = hit.blockstun;
        return;
    }

    ++mComboHits;
    float scale = mComboHits <= 2 ? 1.0f : std::max(0.3f, 1.0f - 0.1f * (float)(mComboHits - 2));
    int damage = std::max(1, (int)std::lround(hit.damage * scale));
    mHealth = std::max(0, mHealth - damage);
    mComboDamage += damage;
    addMeter(damage / 5);

    if (wasAirborne || hit.knockdown || isDefeated())
    {
        mVelX = attackerFacing * mData.knockback;
        mVelY = wasAirborne ? mData.airHitLaunch : mData.knockdownLaunch;
        mPushRemaining = 0.0f;
        enter(FighterState::AirHit);
        return;
    }

    enter(FighterState::Hitstun);
    mStun = hit.hitstun;
}

void Fighter::reattach(int health)
{
    if (mState != FighterState::Dazed)
    {
        return;
    }
    mHealth = std::clamp(health, 1, mData.health);
    enter(FighterState::GetUp);
}

bool Fighter::isThrowable() const
{
    switch (mState)
    {
    case FighterState::Idle:
    case FighterState::Walk:
    case FighterState::Crouch:
    case FighterState::PreJump:
    case FighterState::Landing:
    case FighterState::Dash:
        return true;
    case FighterState::Attack:
        return !mAttackInAir && !mLaunched && !isInvulnerable();
    default:
        return false;
    }
}

void Fighter::startGrabbing()
{
    mGrabMove = mMove != nullptr ? mMove : mThrowMove;
    enter(FighterState::Grabbing);
}

void Fighter::becomeGrabbed()
{
    mMove = nullptr;
    mLaunched = false;
    mAttackInAir = false;
    mCrouching = false;
    mGuardPose = false;
    mPushRemaining = 0.0f;
    enter(FighterState::Grabbed);
}

bool Fighter::takeThrowTech()
{
    if (mThrowFrames <= 0)
    {
        return false;
    }
    mThrowFrames = 0;
    return true;
}

void Fighter::breakThrow(int pushDirection)
{
    mMove = nullptr;
    mLaunched = false;
    mCrouching = false;
    enter(FighterState::Blockstun);
    mStun = 12;
    mPushRemaining = (float)pushDirection * 20.0f;
}

void Fighter::finishThrow()
{
    mMove = mGrabMove != nullptr ? mGrabMove : mThrowMove;
    mMoveConnected = true;
    mGroupsDone = ~0u;
    enter(FighterState::Attack);
    mStateFrame = mMove->lastActive() + 1;
}

FighterRequests Fighter::takeRequests()
{
    FighterRequests requests = mRequests;
    mRequests = FighterRequests{};
    return requests;
}

const MovePull* Fighter::getActivePull() const
{
    const MoveData* pMove = getCurrentMove();
    if (pMove == nullptr || pMove->pull.speed <= 0.0f || !pMove->pull.frames.covers(mStateFrame))
    {
        return nullptr;
    }
    return &pMove->pull;
}

void Fighter::setMeter(int meter)
{
    mMeter = std::clamp(meter, 0, METER_MAX);
}

std::vector<const TimedBox*> Fighter::getActiveHitboxes() const
{
    std::vector<const TimedBox*> boxes;
    const MoveData* pMove = getCurrentMove();
    if (pMove == nullptr)
    {
        return boxes;
    }
    for (const TimedBox& timed : pMove->hitboxes)
    {
        if (timed.covers(mStateFrame) && (mGroupsDone & (1u << timed.group)) == 0)
        {
            boxes.push_back(&timed);
        }
    }
    return boxes;
}

bool Fighter::canBlock(Guard guard) const
{
    switch (mState)
    {
    case FighterState::Idle:
    case FighterState::Walk:
    case FighterState::Crouch:
    case FighterState::Blockstun:
        break;
    default:
        return false;
    }

    int relative = relativeDirection();
    if (directionX(relative) != -1 || directionY(relative) == 1)
    {
        return false;
    }
    bool crouching = directionY(relative) == -1;
    switch (guard)
    {
    case Guard::Low:
        return crouching;
    case Guard::High:
        return !crouching;
    default:
        return true;
    }
}

std::vector<Rect> Fighter::getHitboxes() const
{
    std::vector<Rect> boxes;
    for (const TimedBox* pBox : getActiveHitboxes())
    {
        boxes.push_back(toWorld(pBox->box, mX, mY, mFacing));
    }
    return boxes;
}

std::vector<Rect> Fighter::getHurtboxes() const
{
    std::vector<Rect> boxes;
    if (isInvulnerable())
    {
        return boxes;
    }

    switch (getStance())
    {
    case Stance::Crouching:
        boxes.push_back(toWorld(mData.hurtCrouching, mX, mY, mFacing));
        break;
    case Stance::Airborne:
        boxes.push_back(toWorld(mData.hurtAirborne, mX, mY, mFacing));
        break;
    default:
        boxes.push_back(toWorld(mData.hurtStanding, mX, mY, mFacing));
        break;
    }

    if (const MoveData* pMove = getCurrentMove())
    {
        for (const TimedBox& timed : pMove->hurtboxes)
        {
            if (timed.covers(mStateFrame))
            {
                boxes.push_back(toWorld(timed.box, mX, mY, mFacing));
            }
        }
    }
    return boxes;
}

Rect Fighter::getPushbox() const
{
    // As tall as the body's hurtbox for the current stance, and lower still when lying down
    float half = mData.pushboxWidth / 2;
    if (mState == FighterState::Knockdown || mState == FighterState::GetUp || mState == FighterState::Dazed || mState == FighterState::KO)
    {
        return Rect{ mX - half, mY, mX + half, mY + mData.hurtCrouching.h * 0.4f };
    }
    const Box* pBody = &mData.hurtStanding;
    if (getStance() == Stance::Airborne)
    {
        pBody = &mData.hurtAirborne;
    }
    else if (getStance() == Stance::Crouching)
    {
        pBody = &mData.hurtCrouching;
    }
    return Rect{ mX - half, mY + pBody->y, mX + half, mY + pBody->y + pBody->h };
}

Stance Fighter::getStance() const
{
    switch (mState)
    {
    case FighterState::Air:
    case FighterState::AirHit:
        return Stance::Airborne;
    case FighterState::Attack:
        if (mAttackInAir || (mLaunched && mY > 0.0f))
        {
            return Stance::Airborne;
        }
        return mCrouching ? Stance::Crouching : Stance::Standing;
    case FighterState::Crouch:
    case FighterState::Knockdown:
    case FighterState::GetUp:
    case FighterState::Dazed:
    case FighterState::KO:
        return Stance::Crouching;
    case FighterState::Hitstun:
    case FighterState::Blockstun:
        return mCrouching ? Stance::Crouching : Stance::Standing;
    default:
        return Stance::Standing;
    }
}

bool Fighter::isInvulnerable() const
{
    switch (mState)
    {
    case FighterState::AirHit:
    case FighterState::Knockdown:
    case FighterState::GetUp:
    case FighterState::Grabbing:
    case FighterState::Grabbed:
    case FighterState::Dazed:
    case FighterState::KO:
        return true;
    case FighterState::Attack:
        return mMove != nullptr && mMove->invincible.covers(mStateFrame);
    default:
        return false;
    }
}

bool Fighter::isLowInvulnerable() const
{
    const MoveData* pMove = getCurrentMove();
    return pMove != nullptr && pMove->lowInvincible.covers(mStateFrame);
}

bool Fighter::isThreatening() const
{
    const MoveData* pMove = getCurrentMove();
    return pMove != nullptr && mStateFrame <= pMove->lastActive();
}

void Fighter::enter(FighterState state)
{
    mState = state;
    mStateFrame = 1;
}

void Fighter::returnToNeutral()
{
    enter(FighterState::Idle);
    mMove = nullptr;
    mCrouching = false;
    mAttackInAir = false;
    mLaunched = false;
    mLandingFrames = mData.landing;
    mStun = 0;
    mPushRemaining = 0.0f;
    mVelX = 0.0f;
    mVelY = 0.0f;
    mComboHits = 0;
    mComboDamage = 0;
}

void Fighter::faceToward(float x)
{
    if (x > mX + 1.0f)
    {
        mFacing = 1;
    }
    else if (x < mX - 1.0f)
    {
        mFacing = -1;
    }
}

int Fighter::relativeDirection() const
{
    return mFacing > 0 ? mInput.direction : mirrorDirection(mInput.direction);
}

void Fighter::readInput(const InputFrame& input)
{
    mInput = input;

    if (mBufferFrames > 0)
    {
        --mBufferFrames;
    }
    if (mCommandFrames > 0)
    {
        --mCommandFrames;
    }
    if (mThrowFrames > 0)
    {
        --mThrowFrames;
    }
    recordInput(input);

    if (mDashRequestFrames > 0)
    {
        --mDashRequestFrames;
    }
    else
    {
        mDashRequest = 0;
    }

    // The second tap of a dash must come back from neutral, so motions like 236236 never dash
    int relative = relativeDirection();
    if (relative == 6 && mPrevRelative != 6)
    {
        if (mPrevRelative == 5 && mTick - mLastForwardTap <= DASH_WINDOW_FRAMES)
        {
            mDashRequest = 1;
            mDashRequestFrames = 3;
        }
        mLastForwardTap = mTick;
    }
    if (relative == 4 && mPrevRelative != 4)
    {
        if (mPrevRelative == 5 && mTick - mLastBackTap <= DASH_WINDOW_FRAMES)
        {
            mDashRequest = -1;
            mDashRequestFrames = 3;
        }
        mLastBackTap = mTick;
    }
}

void Fighter::recordInput(const InputFrame& input)
{
    InputFrame relative = input;
    relative.direction = mFacing > 0 ? input.direction : mirrorDirection(input.direction);
    mHistory.push(relative);
    storeAttackPress(input.pressed);

    ButtonMask attacks = input.pressed & kAttackMask;
    if (attacks != 0)
    {
        mEarlyButtons = findCommands(attacks, InputBuffer::CAPACITY) ? 0 : attacks;
        mEarlyAgo = 0;
    }
    else if (mEarlyButtons != 0)
    {
        // A motion finished just after its button still counts, so pressing a little early isn't punished
        ++mEarlyAgo;
        if (mEarlyAgo > EARLY_PRESS_FRAMES || findCommands(mEarlyButtons, mEarlyAgo))
        {
            mEarlyButtons = 0;
        }
    }

    // Throw is its own button, or LS and LF pressed together
    auto pressedRecently = [this](Button button) {
        for (int ago = 0; ago <= THROW_PRESS_FRAMES; ++ago)
        {
            if (mHistory.get(ago).wasPressed(button))
            {
                return true;
            }
        }
        return false;
    };
    bool pair = (input.wasPressed(Button::LS) && pressedRecently(Button::LF)) || (input.wasPressed(Button::LF) && pressedRecently(Button::LS));
    if (input.wasPressed(Button::Throw) || pair)
    {
        mThrowFrames = ATTACK_BUFFER_FRAMES;
        mBackThrow = directionX(relative.direction) == -1;
    }
}

bool Fighter::findCommands(ButtonMask buttons, int latestAgo)
{
    struct Match
    {
        const MoveData* pMove;
        int ago;
    };
    std::vector<Match> matches;
    for (const MoveData* pMove : mCommands)
    {
        if ((pMove->command.buttons & buttons) == 0)
        {
            continue;
        }
        int ago = findMotion(mHistory, pMove->command);
        if (ago >= 0 && ago <= latestAgo)
        {
            matches.push_back({ pMove, ago });
        }
    }
    if (matches.empty())
    {
        return false;
    }

    // The super first, then the motion finished most recently, then the longer motion
    std::stable_sort(matches.begin(), matches.end(), [](const Match& a, const Match& b) {
        if (commandRank(a.pMove) != commandRank(b.pMove))
        {
            return commandRank(a.pMove) < commandRank(b.pMove);
        }
        if (a.ago != b.ago)
        {
            return a.ago < b.ago;
        }
        return a.pMove->command.motion.size() > b.pMove->command.motion.size();
    });
    mPendingCommands.clear();
    for (const Match& match : matches)
    {
        mPendingCommands.push_back(match.pMove);
    }
    mCommandFrames = ATTACK_BUFFER_FRAMES;
    return true;
}

void Fighter::storeAttackPress(ButtonMask pressed)
{
    for (Button button : kAttackPriority)
    {
        if ((pressed & maskOf(button)) != 0)
        {
            mBufferedAttack = button;
            mBufferFrames = ATTACK_BUFFER_FRAMES;
            return;
        }
    }
}

bool Fighter::takeBufferedAttack(Button& button)
{
    if (mBufferFrames <= 0)
    {
        return false;
    }
    button = mBufferedAttack;
    mBufferFrames = 0;
    return true;
}

const MoveData* Fighter::takeCommand(CancelLevel level)
{
    if (mCommandFrames <= 0)
    {
        return nullptr;
    }
    for (const MoveData* pMove : mPendingCommands)
    {
        if (level == CancelLevel::FromSpecial && pMove->kind != MoveKind::Super)
        {
            continue;
        }
        if (pMove->meterCost > mMeter || (pMove->projectile.spawnFrame > 0 && mProjectileActive))
        {
            continue;
        }
        mCommandFrames = 0;
        mPendingCommands.clear();
        mBufferFrames = 0;
        mThrowFrames = 0;
        return pMove;
    }
    return nullptr;
}

bool Fighter::takeThrow()
{
    if (mThrowFrames <= 0 || mThrowMove == nullptr)
    {
        return false;
    }
    mThrowFrames = 0;
    mBufferFrames = 0;
    return true;
}

void Fighter::actOnGround(const OpponentView& opponent)
{
    mActionableThisStep = true;
    faceToward(opponent.x);
    int relative = relativeDirection();
    int dx = directionX(relative);
    int dy = directionY(relative);

    if (const MoveData* pCommand = takeCommand(CancelLevel::Neutral))
    {
        startMove(pCommand, Stance::Standing);
        return;
    }
    if (takeThrow())
    {
        startThrow();
        return;
    }
    Button button = Button::LS;
    if (takeBufferedAttack(button))
    {
        startNormal(dy == -1 ? Stance::Crouching : Stance::Standing, button);
        if (mState == FighterState::Attack)
        {
            return;
        }
    }
    if (dy == 1)
    {
        enter(FighterState::PreJump);
        return;
    }
    if (mDashRequest != 0)
    {
        mDashDir = mDashRequest;
        mDashRequest = 0;
        mDashRequestFrames = 0;
        enter(FighterState::Dash);
        updateDash();
        return;
    }
    if (dy == -1)
    {
        mCrouching = true;
        mGuardPose = dx == -1 && opponent.threatening;
        if (mState != FighterState::Crouch)
        {
            enter(FighterState::Crouch);
        }
        return;
    }

    mCrouching = false;
    if (dx == -1 && opponent.threatening)
    {
        mGuardPose = true;
        if (mState != FighterState::Idle)
        {
            enter(FighterState::Idle);
        }
        return;
    }
    if (dx != 0)
    {
        mX += (float)(mFacing * dx) * (dx > 0 ? mData.walkForward : mData.walkBack);
        if (mState != FighterState::Walk)
        {
            enter(FighterState::Walk);
        }
        return;
    }
    if (mState != FighterState::Idle)
    {
        enter(FighterState::Idle);
    }
}

void Fighter::startNormal(Stance stance, Button button)
{
    startMove(mNormals[(int)stance][(int)button], stance);
}

void Fighter::startMove(const MoveData* pMove, Stance stance)
{
    if (pMove == nullptr)
    {
        return;
    }
    mMove = pMove;
    ++mMovesStarted;
    mMoveConnected = false;
    mArmorUsed = false;
    mGroupsDone = 0;
    mLaunched = false;
    mAttackInAir = stance == Stance::Airborne;
    mCrouching = stance == Stance::Crouching;
    if (pMove->meterCost > 0)
    {
        addMeter(-pMove->meterCost);
    }
    else if (pMove->kind == MoveKind::Special)
    {
        addMeter(20);
    }
    enter(FighterState::Attack);
    applyMoveFrame();
}

void Fighter::startThrow()
{
    startMove(mThrowMove, Stance::Standing);
}

void Fighter::applyMoveFrame()
{
    const MoveData& move = *mMove;
    for (const MoveMotion& step : move.motion)
    {
        if (step.frames.covers(mStateFrame) && !(move.stopOnContact && mMoveConnected))
        {
            mX += (float)mFacing * step.speed;
        }
    }
    if (move.launch.frame > 0 && mStateFrame == move.launch.frame)
    {
        mLaunched = true;
        mVelX = (float)mFacing * move.launch.forward;
        mVelY = move.launch.up;
    }
    if (move.projectile.spawnFrame == mStateFrame)
    {
        mRequests.pProjectile = mMove;
    }
    if (move.superFreeze > 0 && mStateFrame == 1)
    {
        mRequests.superFreeze = move.superFreeze;
    }
}

void Fighter::updateAttack(const OpponentView& opponent)
{
    if (mAttackInAir && stepAirborne())
    {
        mMove = nullptr;
        mAttackInAir = false;
        mLandingFrames = mData.landing;
        enter(FighterState::Landing);
        return;
    }
    if (mLaunched && stepAirborne())
    {
        mLandingFrames = std::max(1, mMove->landingRecovery);
        mMove = nullptr;
        mLaunched = false;
        enter(FighterState::Landing);
        return;
    }
    applyMoveFrame();

    if (mMoveConnected && !mAttackInAir && !mLaunched)
    {
        const MoveData* pCommand = nullptr;
        if (mMove->kind == MoveKind::Normal && mMove->specialCancel)
        {
            pCommand = takeCommand(CancelLevel::FromNormal);
        }
        else if (mMove->kind == MoveKind::Special && mMove->superCancel)
        {
            pCommand = takeCommand(CancelLevel::FromSpecial);
        }
        if (pCommand != nullptr)
        {
            startMove(pCommand, Stance::Standing);
            return;
        }
    }

    // A special finished just after its button replaces the normal that button started, if it hasn't hit yet
    if (mMove->kind == MoveKind::Normal && !mMoveConnected && !mAttackInAir && mStateFrame <= EARLY_PRESS_FRAMES + 1)
    {
        if (const MoveData* pCommand = takeCommand(CancelLevel::Neutral))
        {
            startMove(pCommand, Stance::Standing);
            return;
        }
    }

    // A throw pressed a frame or two after a light attack started replaces it
    if (isLightNormal(mMove) && !mAttackInAir && mStateFrame <= THROW_PRESS_FRAMES + 1 && takeThrow())
    {
        startThrow();
        return;
    }

    Button button = Button::LS;
    if (mMove->chain && mMoveConnected && !mAttackInAir && mBufferFrames > 0 && isLight(mBufferedAttack))
    {
        takeBufferedAttack(button);
        bool crouch = directionY(relativeDirection()) == -1;
        startNormal(crouch ? Stance::Crouching : Stance::Standing, button);
        return;
    }

    if (mStateFrame > mMove->totalFrames())
    {
        if (mAttackInAir)
        {
            mMove = nullptr;
            mAttackInAir = false;
            enter(FighterState::Air);
        }
        else if (mLaunched)
        {
            // Still falling: the move ends when it lands
        }
        else
        {
            returnToNeutral();
            actOnGround(opponent);
        }
    }
}

int Fighter::dashFrames() const
{
    return std::max(1, mDashDir > 0 ? mData.dashForwardFrames : mData.dashBackFrames);
}

void Fighter::updateDash()
{
    float distance = mDashDir > 0 ? mData.dashForwardDistance : mData.dashBackDistance;
    float frames = (float)dashFrames();
    float moved = easeOut(mStateFrame / frames) - easeOut((mStateFrame - 1) / frames);
    mX += (float)(mFacing * mDashDir) * distance * moved;
}

bool Fighter::stepAirborne()
{
    mX += mVelX;
    mVelY -= mData.gravity;
    mY += mVelY;
    if (mY <= 0.0f)
    {
        mY = 0.0f;
        mVelX = 0.0f;
        mVelY = 0.0f;
        return true;
    }
    return false;
}

void Fighter::applySlide()
{
    if (mPushRemaining == 0.0f)
    {
        return;
    }
    float step = std::fabs(mPushRemaining) <= 1.0f ? mPushRemaining : mPushRemaining * 0.25f;
    mX += step;
    mPushRemaining -= step;
    mLastSlide = step;
}
