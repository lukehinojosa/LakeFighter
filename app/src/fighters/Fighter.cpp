#include "Fighter.h"

#include <algorithm>
#include <cmath>
#include <string>

#include "../input/Direction.h"

namespace
{
    // Strongest first, so pressing two attacks together picks the heavier one
    const Button kAttackPriority[6] = { Button::HS, Button::HF, Button::MS, Button::MF, Button::LS, Button::LF };

    bool isLight(Button button)
    {
        return button == Button::LS || button == Button::LF;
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
    default:
        return "?";
    }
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
    returnToNeutral();
}

void Fighter::update(const InputFrame& input, const OpponentView& opponent)
{
    ++mTick;
    ++mStateFrame;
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
        if (mStateFrame > mData.landing)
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
        if (mStateFrame > mData.knockdownFrames)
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
    }

    mPrevRelative = relativeDirection();
}

void Fighter::bufferDuringHitstop(const InputFrame& input)
{
    for (Button button : kAttackPriority)
    {
        if ((input.pressed & maskOf(button)) != 0)
        {
            mBufferedAttack = button;
            mBufferFrames = ATTACK_BUFFER_FRAMES;
            return;
        }
    }
}

void Fighter::onAttackConnected()
{
    mMoveConnected = true;
    mMoveHitDone = true;
}

void Fighter::receiveHit(const MoveData& move, int attackerFacing, bool blocked)
{
    bool wasAirborne = isAirborne();
    mMove = nullptr;
    mGuardPose = false;
    mPushRemaining = attackerFacing * (blocked ? move.pushbackBlock : move.pushbackHit);

    if (blocked)
    {
        mCrouching = directionY(relativeDirection()) == -1;
        enter(FighterState::Blockstun);
        mStun = move.blockstun;
        return;
    }

    ++mComboHits;
    float scale = mComboHits <= 2 ? 1.0f : std::max(0.3f, 1.0f - 0.1f * (float)(mComboHits - 2));
    int damage = std::max(1, (int)std::lround(move.damage * scale));
    mHealth = std::max(0, mHealth - damage);
    mComboDamage += damage;

    if (wasAirborne || move.knockdown)
    {
        mVelX = attackerFacing * mData.knockback;
        mVelY = wasAirborne ? mData.airHitLaunch : mData.knockdownLaunch;
        mPushRemaining = 0.0f;
        enter(FighterState::AirHit);
        return;
    }

    enter(FighterState::Hitstun);
    mStun = move.hitstun;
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
    const MoveData* pMove = getCurrentMove();
    if (pMove == nullptr || mMoveHitDone)
    {
        return boxes;
    }
    for (const TimedBox& timed : pMove->hitboxes)
    {
        if (timed.covers(mStateFrame))
        {
            boxes.push_back(toWorld(timed.box, mX, mY, mFacing));
        }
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
    if (mState == FighterState::Knockdown || mState == FighterState::GetUp)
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
        if (mAttackInAir)
        {
            return Stance::Airborne;
        }
        return mCrouching ? Stance::Crouching : Stance::Standing;
    case FighterState::Crouch:
    case FighterState::Knockdown:
    case FighterState::GetUp:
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
    return mState == FighterState::AirHit || mState == FighterState::Knockdown || mState == FighterState::GetUp;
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
    storeAttackPress(input.pressed);

    if (mDashRequestFrames > 0)
    {
        --mDashRequestFrames;
    }
    else
    {
        mDashRequest = 0;
    }

    int relative = relativeDirection();
    if (relative == 6 && mPrevRelative != 6)
    {
        if (mTick - mLastForwardTap <= DASH_WINDOW_FRAMES)
        {
            mDashRequest = 1;
            mDashRequestFrames = 3;
        }
        mLastForwardTap = mTick;
    }
    if (relative == 4 && mPrevRelative != 4)
    {
        if (mTick - mLastBackTap <= DASH_WINDOW_FRAMES)
        {
            mDashRequest = -1;
            mDashRequestFrames = 3;
        }
        mLastBackTap = mTick;
    }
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

void Fighter::actOnGround(const OpponentView& opponent)
{
    mActionableThisStep = true;
    faceToward(opponent.x);
    int relative = relativeDirection();
    int dx = directionX(relative);
    int dy = directionY(relative);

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
    const MoveData* pMove = mNormals[(int)stance][(int)button];
    if (pMove == nullptr)
    {
        return;
    }
    mMove = pMove;
    mMoveConnected = false;
    mMoveHitDone = false;
    mAttackInAir = stance == Stance::Airborne;
    mCrouching = stance == Stance::Crouching;
    enter(FighterState::Attack);
}

void Fighter::updateAttack(const OpponentView& opponent)
{
    if (mAttackInAir && stepAirborne())
    {
        mMove = nullptr;
        mAttackInAir = false;
        enter(FighterState::Landing);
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
