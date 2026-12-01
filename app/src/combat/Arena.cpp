#include "Arena.h"

#include <algorithm>
#include <cmath>

namespace
{
    const float kProjectileThreatRange = 160.0f; // How close a projectile gets before holding back guards against it
}

Rect Arena::Projectile::bounds() const
{
    return toWorld(pMove->projectile.box, x, y, facing);
}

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
    mFreeze = 0;
    mProjectiles.clear();
    mGrab = Grab{};
    mAdvantage = Advantage{};
    mTracking = false;
}

void Arena::tick(const InputFrame& firstInput, const InputFrame& secondInput)
{
    const InputFrame* inputs[2] = { &firstInput, &secondInput };
    if (mFreeze > 0 || mHitstop > 0)
    {
        if (mFreeze > 0)
        {
            --mFreeze;
        }
        else
        {
            --mHitstop;
        }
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
        views[i] = OpponentView{ mFighters[1 - i].getX(), isThreatened(i) };
    }
    for (int i = 0; i < 2; ++i)
    {
        mFighters[i].update(*inputs[i], views[i]);
    }

    applyPulls();
    clampToStage();
    separatePushboxes();
    limitSeparation(before);
    updateGrab();
    handleRequests();
    moveProjectiles();
    trackAdvantage();
    resolveHits();

    for (int i = 0; i < 2; ++i)
    {
        bool active = std::any_of(mProjectiles.begin(), mProjectiles.end(), [i](const Projectile& p) { return p.owner == i; });
        mFighters[i].setProjectileActive(active);
    }
}

bool Arena::isThreatened(int defender) const
{
    const Fighter& target = mFighters[defender];
    if (mFighters[1 - defender].isThreatening())
    {
        return true;
    }
    for (const Projectile& projectile : mProjectiles)
    {
        float ahead = (target.getX() - projectile.x) * (float)projectile.facing;
        if (projectile.owner != defender && ahead > 0.0f && ahead < kProjectileThreatRange)
        {
            return true;
        }
    }
    return false;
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

void Arena::applyPulls()
{
    for (int i = 0; i < 2; ++i)
    {
        const MovePull* pPull = mFighters[i].getActivePull();
        Fighter& other = mFighters[1 - i];
        if (pPull == nullptr)
        {
            continue;
        }
        float offset = other.getX() - mFighters[i].getX();
        if (std::fabs(offset) <= pPull->range)
        {
            float step = std::min(pPull->speed, std::fabs(offset));
            other.setX(other.getX() - (offset > 0.0f ? step : -step));
        }
    }
}

void Arena::handleRequests()
{
    for (int i = 0; i < 2; ++i)
    {
        Fighter& fighter = mFighters[i];
        FighterRequests requests = fighter.takeRequests();
        if (requests.pProjectile != nullptr)
        {
            const ProjectileData& data = requests.pProjectile->projectile;
            Projectile projectile;
            projectile.owner = i;
            projectile.facing = fighter.getFacing();
            projectile.x = fighter.getX() + (float)projectile.facing * data.originX;
            projectile.y = fighter.getY() + data.originY;
            projectile.pMove = requests.pProjectile;
            projectile.hit = requests.pProjectile->baseHit();
            mProjectiles.push_back(projectile);
        }
        if (requests.superFreeze > 0)
        {
            mFreeze = std::max(mFreeze, requests.superFreeze);
            mFreezeOwner = i;
        }
    }
}

void Arena::moveProjectiles()
{
    for (Projectile& projectile : mProjectiles)
    {
        projectile.x += (float)projectile.facing * projectile.pMove->projectile.speed;
        ++projectile.age;
    }

    // Projectiles from opposite sides cancel each other out
    std::vector<bool> gone(mProjectiles.size(), false);
    for (size_t a = 0; a < mProjectiles.size(); ++a)
    {
        for (size_t b = a + 1; b < mProjectiles.size(); ++b)
        {
            if (mProjectiles[a].owner != mProjectiles[b].owner && overlaps(mProjectiles[a].bounds(), mProjectiles[b].bounds()))
            {
                gone[a] = true;
                gone[b] = true;
            }
        }
    }
    std::vector<Projectile> kept;
    for (size_t i = 0; i < mProjectiles.size(); ++i)
    {
        const Projectile& projectile = mProjectiles[i];
        bool onStage = projectile.x > -40.0f && projectile.x < mSettings.stageWidth + 40.0f;
        if (!gone[i] && onStage && projectile.age <= projectile.pMove->projectile.lifetime)
        {
            kept.push_back(projectile);
        }
    }
    mProjectiles = std::move(kept);
}

void Arena::updateGrab()
{
    if (!mGrab.active)
    {
        return;
    }
    ++mGrab.frames;
    Fighter& attacker = mFighters[mGrab.attacker];
    Fighter& defender = mFighters[1 - mGrab.attacker];
    if (defender.takeThrowTech())
    {
        breakThrow();
        return;
    }
    if (mGrab.frames < defender.getData().throwTechWindow)
    {
        return;
    }

    // A back throw lands the opponent behind the thrower, flying the other way
    int direction = attacker.getFacing();
    if (attacker.isBackThrow())
    {
        defender.setX(attacker.getX() - (float)direction * attacker.getData().pushboxWidth);
        direction = -direction;
    }
    defender.receiveHit(mGrab.hit, MoveKind::Throw, direction, false);
    attacker.finishThrow();
    mHitstop = mGrab.hit.hitstop;
    startTracking(mGrab.attacker, false);
    mGrab.active = false;
}

void Arena::breakThrow()
{
    Fighter& a = mFighters[0];
    Fighter& b = mFighters[1];
    int aSide = a.getX() <= b.getX() ? -1 : 1;
    a.breakThrow(aSide);
    b.breakThrow(-aSide);
    mGrab.active = false;
    mTracking = false;
    ++mThrowTechs;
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

    std::vector<const TimedBox*> boxes = striker.getActiveHitboxes();
    if (pMove->kind == MoveKind::Throw)
    {
        // Throws reach for the body itself, so they ignore hurtboxes but not throw invincibility
        if (!target.isThrowable())
        {
            return {};
        }
        Rect body = target.getPushbox();
        for (const TimedBox* pBox : boxes)
        {
            if (overlaps(toWorld(pBox->box, striker.getX(), striker.getY(), striker.getFacing()), body))
            {
                return HitEvent{ &pBox->hit, MoveKind::Throw, false, true };
            }
        }
        return {};
    }

    std::vector<Rect> hurtboxes = target.getHurtboxes();
    for (const TimedBox* pBox : boxes)
    {
        if (pBox->hit.guard == Guard::Low && target.isLowInvulnerable())
        {
            continue;
        }
        Rect hit = toWorld(pBox->box, striker.getX(), striker.getY(), striker.getFacing());
        for (const Rect& hurt : hurtboxes)
        {
            if (overlaps(hit, hurt))
            {
                return HitEvent{ &pBox->hit, pMove->kind, target.canBlock(pBox->hit.guard), false };
            }
        }
    }
    return {};
}

void Arena::resolveHits()
{
    // Everything is checked before anything is applied, so two attacks landing on the same step trade
    HitEvent hits[2] = { findHit(0), findHit(1) };
    if (hits[0].isThrow && hits[1].isThrow)
    {
        breakThrow();
        return;
    }
    for (int i = 0; i < 2; ++i)
    {
        if (hits[i].isThrow && hits[1 - i].pHit != nullptr)
        {
            hits[i] = HitEvent{}; // A strike beats a throw on the same step
        }
    }

    std::vector<std::pair<size_t, bool>> projectileHits;
    for (size_t index = 0; index < mProjectiles.size(); ++index)
    {
        const Projectile& projectile = mProjectiles[index];
        const Fighter& target = mFighters[1 - projectile.owner];
        Rect bounds = projectile.bounds();
        for (const Rect& hurt : target.getHurtboxes())
        {
            if (overlaps(bounds, hurt))
            {
                projectileHits.push_back({ index, target.canBlock(projectile.hit.guard) });
                break;
            }
        }
    }

    int hitstop = 0;
    for (int attacker = 0; attacker < 2; ++attacker)
    {
        const HitEvent& hit = hits[attacker];
        if (hit.pHit == nullptr)
        {
            continue;
        }
        if (hit.isThrow)
        {
            mGrab = Grab{ true, attacker, 0, *hit.pHit };
            mFighters[attacker].startGrabbing();
            mFighters[1 - attacker].becomeGrabbed();
            continue;
        }
        mFighters[attacker].onAttackConnected(*hit.pHit, hit.blocked);
        mFighters[1 - attacker].receiveHit(*hit.pHit, hit.kind, mFighters[attacker].getFacing(), hit.blocked);
        hitstop = std::max(hitstop, hit.pHit->hitstop);
        startTracking(attacker, hit.blocked);
    }

    std::vector<bool> spent(mProjectiles.size(), false);
    for (const auto& entry : projectileHits)
    {
        const Projectile& projectile = mProjectiles[entry.first];
        Fighter& target = mFighters[1 - projectile.owner];
        if (target.getState() == FighterState::Grabbed)
        {
            continue;
        }
        mFighters[projectile.owner].onProjectileConnected(projectile.hit, entry.second);
        target.receiveHit(projectile.hit, MoveKind::Special, projectile.facing, entry.second);
        hitstop = std::max(hitstop, projectile.hit.hitstop);
        startTracking(projectile.owner, entry.second);
        spent[entry.first] = true;
    }
    std::vector<Projectile> kept;
    for (size_t i = 0; i < mProjectiles.size(); ++i)
    {
        if (!spent[i])
        {
            kept.push_back(mProjectiles[i]);
        }
    }
    mProjectiles = std::move(kept);
    mHitstop = std::max(mHitstop, hitstop);
}

void Arena::startTracking(int attacker, bool blocked)
{
    mTracking = true;
    mTrackAttacker = attacker;
    mTrackBlocked = blocked;
    mTrackFrames = 0;
    mAttackerReady = -1;
    mDefenderReady = -1;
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
