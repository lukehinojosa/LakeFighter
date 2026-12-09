#include "Arena.h"

#include "../input/Direction.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace
{
    const float kProjectileThreatRange = 160.0f; // How close a projectile gets before holding back guards against it
    const float kStrikeThreatRange = 150.0f; // An attack further off than this isn't worth guarding against yet
    const float kTeammateDrift = 0.5f; // How fast overlapping teammates ease apart, slow enough to walk through
}

Rect Arena::Projectile::bounds() const
{
    return toWorld(pMove->projectile.box, x, y, facing);
}

Arena::Arena(Settings settings) : mSettings(settings), mLeft(0.0f), mRight(settings.stageWidth)
{
}

std::uint32_t Arena::checksum() const
{
    state::Hasher hasher;
    const_cast<Arena*>(this)->visitState(hasher); // The hasher only reads
    return hasher.get();
}

// Separate from the defaulted form because GCC can't use Settings' defaults inside Arena's own declaration
Arena::Arena(const CharacterData& first, const CharacterData& second) : Arena(first, second, Settings{})
{
}

Arena::Arena(const CharacterData& first, const CharacterData& second, Settings settings) : Arena(settings)
{
    addFighter(first, 0.0f, 1, 0);
    addFighter(second, 0.0f, -1, 1);
    reset();
}

int Arena::addFighter(const CharacterData& data, float x, int facing, int team)
{
    int slot = 0;
    while (slot < (int)mSlots.size() && mSlots[slot].pFighter != nullptr)
    {
        ++slot;
    }
    if (slot == (int)mSlots.size())
    {
        mSlots.emplace_back();
    }
    mSlots[slot].pFighter = std::make_unique<Fighter>(data, x, facing);
    mSlots[slot].team = team;
    mSlots[slot].lastAttacker = -1;
    mSlots[slot].before = x;
    mSlots[slot].target = -1;
    mSlots[slot].turnFrames = 0;
    return slot;
}

void Arena::removeFighter(int slot)
{
    if (!isActive(slot))
    {
        return;
    }
    if (mGrab.active && (mGrab.attacker == slot || mGrab.defender == slot))
    {
        int other = mGrab.attacker == slot ? mGrab.defender : mGrab.attacker;
        if (isActive(other))
        {
            getFighter(other).breakThrow(getFighter(other).getX() < getFighter(slot).getX() ? -1 : 1);
        }
        mGrab.active = false;
    }
    if (mTracking && (mTrackAttacker == slot || mTrackDefender == slot))
    {
        mTracking = false;
    }
    mProjectiles.erase(std::remove_if(mProjectiles.begin(), mProjectiles.end(), [slot](const Projectile& p) { return p.owner == slot; }),
                       mProjectiles.end());
    mSlots[slot].pFighter.reset();
    for (Slot& other : mSlots)
    {
        if (other.lastAttacker == slot)
        {
            other.lastAttacker = -1;
        }
        if (other.target == slot)
        {
            other.target = -1; // So a newcomer in the same slot isn't taken for the old target
        }
    }
}

void Arena::reset()
{
    float center = mSettings.stageWidth / 2;
    if (isActive(0))
    {
        getFighter(0).reset(center - mSettings.startGap / 2, 1);
    }
    if (isActive(1))
    {
        getFighter(1).reset(center + mSettings.startGap / 2, -1);
    }
    clearEffects();
}

void Arena::clearEffects()
{
    mHitstop = 0;
    mFreeze = 0;
    mProjectiles.clear();
    mGrab = Grab{};
    mAdvantage = Advantage{};
    mTracking = false;
}

void Arena::setBounds(float left, float right)
{
    mLeft = std::max(0.0f, left);
    mRight = std::min(mSettings.stageWidth, right);
}

void Arena::tick(const InputFrame& firstInput, const InputFrame& secondInput)
{
    tick(std::vector<InputFrame>{ firstInput, secondInput });
}

void Arena::tick(const std::vector<InputFrame>& inputs)
{
    mContacts.clear();
    mStrikes.clear();
    ++mStep;
    const InputFrame none;
    auto inputFor = [&](int slot) -> const InputFrame& { return slot < (int)inputs.size() ? inputs[slot] : none; };
    int count = (int)mSlots.size();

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
        for (int slot = 0; slot < count; ++slot)
        {
            if (isActive(slot))
            {
                getFighter(slot).bufferDuringHitstop(inputFor(slot));
            }
        }
        return;
    }

    std::vector<OpponentView> views(count);
    for (int slot = 0; slot < count; ++slot)
    {
        if (!isActive(slot))
        {
            continue;
        }
        Fighter& fighter = getFighter(slot);
        mSlots[slot].before = fighter.getX();
        int target = mSlots[slot].choosesTarget ? chooseTarget(slot, inputFor(slot)) : findTarget(slot);
        float targetX = fighter.getX() + (float)fighter.getFacing() * 100.0f;
        if (target >= 0)
        {
            targetX = getFighter(target).getX();
        }
        else if (mSlots[slot].hasFocus)
        {
            targetX = mSlots[slot].focusX;
        }
        else if (mHasFocus)
        {
            targetX = mFocusX;
        }
        else if (directionX(inputFor(slot).direction) != 0)
        {
            targetX = fighter.getX() + (float)directionX(inputFor(slot).direction) * 100.0f; // Nobody to face: the way it walks
        }
        views[slot] = OpponentView{ targetX, isThreatened(slot) };
    }
    for (int slot = 0; slot < count; ++slot)
    {
        if (isActive(slot))
        {
            getFighter(slot).update(inputFor(slot), views[slot]);
        }
    }

    applyPulls();
    clampToStage();
    separatePushboxes();
    limitSeparation();
    updateGrab();
    handleRequests();
    moveProjectiles();
    trackAdvantage();
    resolveHits();

    for (int slot = 0; slot < count; ++slot)
    {
        if (isActive(slot))
        {
            bool active = std::any_of(mProjectiles.begin(), mProjectiles.end(), [slot](const Projectile& p) { return p.owner == slot; });
            getFighter(slot).setProjectileActive(active);
        }
    }
}

void Arena::setFocus(float x)
{
    mHasFocus = true;
    mFocusX = x;
}

void Arena::setFocus(int slot, float x)
{
    if (slot >= 0 && slot < (int)mSlots.size())
    {
        mSlots[slot].hasFocus = true;
        mSlots[slot].focusX = x;
    }
}

void Arena::clearFocus()
{
    mHasFocus = false;
    for (Slot& slot : mSlots)
    {
        slot.hasFocus = false;
    }
}

void Arena::recordStrike(int attacker, int target, const std::string& source, int damage, bool blocked)
{
    Strike strike;
    strike.attacker = attacker;
    strike.target = target;
    strike.attackerName = isActive(attacker) ? getFighter(attacker).getData().name : "";
    strike.targetName = isActive(target) ? getFighter(target).getData().name : "";
    strike.source = source;
    strike.damage = damage;
    strike.blocked = blocked;
    mStrikes.push_back(std::move(strike));
}

std::vector<Arena::ContactEvent> Arena::takeContacts()
{
    return std::exchange(mContacts, {});
}

void Arena::removeProjectile(int index)
{
    if (index >= 0 && index < (int)mProjectiles.size())
    {
        mProjectiles.erase(mProjectiles.begin() + index);
    }
}

bool Arena::opposed(int a, int b) const
{
    return a != b && isActive(a) && isActive(b) && mSlots[a].team != mSlots[b].team;
}

bool Arena::isSolid(int slot) const
{
    return isActive(slot) && !getFighter(slot).isDefeated();
}

int Arena::findTarget(int slot) const
{
    int best = -1;
    float bestDistance = 0.0f;
    for (int other = 0; other < (int)mSlots.size(); ++other)
    {
        if (!opposed(slot, other) || getFighter(other).isDefeated())
        {
            continue;
        }
        float distance = std::fabs(getFighter(other).getX() - getFighter(slot).getX());
        if (best < 0 || distance < bestDistance)
        {
            best = other;
            bestDistance = distance;
        }
    }
    return best;
}

void Arena::setChoosesTarget(int slot, bool choosesTarget)
{
    if (slot >= 0 && slot < (int)mSlots.size())
    {
        mSlots[slot].choosesTarget = choosesTarget;
        mSlots[slot].target = -1;
        mSlots[slot].turnFrames = 0;
    }
}

int Arena::findTargetOnSide(int slot, int side) const
{
    int best = -1;
    float bestDistance = 0.0f;
    float x = getFighter(slot).getX();
    for (int other = 0; other < (int)mSlots.size(); ++other)
    {
        if (!opposed(slot, other) || getFighter(other).isDefeated())
        {
            continue;
        }
        float offset = (getFighter(other).getX() - x) * (float)side;
        if (offset > 0.0f && (best < 0 || offset < bestDistance))
        {
            best = other;
            bestDistance = offset;
        }
    }
    return best;
}

int Arena::chooseTarget(int slot, const InputFrame& input)
{
    Slot& me = mSlots[slot];
    bool kept = me.target >= 0 && opposed(slot, me.target) && !getFighter(me.target).isDefeated();
    if (!kept)
    {
        me.target = findTarget(slot);
        me.turnFrames = 0;
    }
    if (me.target < 0)
    {
        return -1;
    }

    // Walking away from the target toward someone behind turns to them, once it has gone on long enough that it
    // isn't a step back or a guard, and never mid-move, so combos aren't thrown off
    const Fighter& fighter = getFighter(slot);
    const Fighter& target = getFighter(me.target);
    int side = target.getX() >= fighter.getX() ? 1 : -1;
    int behind = findTargetOnSide(slot, -side);
    FighterState state = fighter.getState();
    bool free = state == FighterState::Idle || state == FighterState::Walk || state == FighterState::Crouch;
    if (behind >= 0 && free && directionX(input.direction) == -side && !target.isThreatening())
    {
        if (++me.turnFrames >= TURN_FRAMES)
        {
            me.target = behind;
            me.turnFrames = 0;
        }
    }
    else
    {
        me.turnFrames = 0;
    }
    return me.target;
}

bool Arena::isThreatened(int defender) const
{
    if (!isActive(defender))
    {
        return false;
    }
    const Fighter& target = getFighter(defender);
    for (int other = 0; other < (int)mSlots.size(); ++other)
    {
        if (opposed(defender, other) && getFighter(other).isThreatening() &&
            std::fabs(getFighter(other).getX() - target.getX()) < kStrikeThreatRange)
        {
            return true;
        }
    }
    for (const Projectile& projectile : mProjectiles)
    {
        float ahead = (target.getX() - projectile.x) * (float)projectile.facing;
        if (projectile.team != mSlots[defender].team && ahead > 0.0f && ahead < kProjectileThreatRange)
        {
            return true;
        }
    }
    return false;
}

void Arena::clampToStage()
{
    for (int slot = 0; slot < (int)mSlots.size(); ++slot)
    {
        if (!isActive(slot))
        {
            continue;
        }
        Fighter& fighter = getFighter(slot);
        float half = fighter.getData().pushboxWidth / 2;
        float x = std::clamp(fighter.getX(), mLeft + half, mRight - half);
        float delta = x - fighter.getX();
        fighter.setX(x);

        // Pushback against the wall moves the attacker back instead, so pressure can't go on forever
        int attacker = mSlots[slot].lastAttacker;
        if (delta != 0.0f && fighter.getLastSlide() != 0.0f && isActive(attacker) && !getFighter(attacker).isAirborne())
        {
            Fighter& other = getFighter(attacker);
            other.setX(other.getX() + delta);
        }
    }
}

void Arena::separatePushboxes()
{
    for (int a = 0; a < (int)mSlots.size(); ++a)
    {
        for (int b = a + 1; b < (int)mSlots.size(); ++b)
        {
            if (!isSolid(a) || !isSolid(b))
            {
                continue;
            }
            if (opposed(a, b))
            {
                separatePair(getFighter(a), getFighter(b));
                continue;
            }
            // Teammates walk through each other, only drifting apart so they don't stack into one
            Fighter& first = getFighter(a);
            Fighter& second = getFighter(b);
            if (overlaps(first.getPushbox(), second.getPushbox()))
            {
                float side = first.getX() < second.getX() || (first.getX() == second.getX() && a < b) ? -1.0f : 1.0f;
                first.setX(std::clamp(first.getX() + side * kTeammateDrift, mLeft, mRight));
                second.setX(std::clamp(second.getX() - side * kTeammateDrift, mLeft, mRight));
            }
        }
    }
}

void Arena::separatePair(Fighter& a, Fighter& b)
{
    Rect boxA = a.getPushbox();
    Rect boxB = b.getPushbox();
    if (!overlaps(boxA, boxB))
    {
        return;
    }

    bool aIsLeft = a.getX() < b.getX() || (a.getX() == b.getX() && a.getFacing() > 0);
    Fighter& left = aIsLeft ? a : b;
    Fighter& right = aIsLeft ? b : a;

    float overlap = std::min(boxA.right, boxB.right) - std::max(boxA.left, boxB.left);
    float leftShift = overlap / 2;
    float rightShift = overlap / 2;

    float leftRoom = std::max(0.0f, left.getX() - left.getData().pushboxWidth / 2 - mLeft);
    if (leftShift > leftRoom)
    {
        rightShift += leftShift - leftRoom;
        leftShift = leftRoom;
    }
    float rightRoom = std::max(0.0f, mRight - right.getData().pushboxWidth / 2 - right.getX());
    if (rightShift > rightRoom)
    {
        leftShift += rightShift - rightRoom;
        rightShift = rightRoom;
    }
    left.setX(left.getX() - leftShift);
    right.setX(right.getX() + rightShift);
}

void Arena::limitSeparation()
{
    if (mSettings.maxSeparation <= 0.0f)
    {
        return;
    }
    for (int a = 0; a < (int)mSlots.size(); ++a)
    {
        for (int b = a + 1; b < (int)mSlots.size(); ++b)
        {
            if (!opposed(a, b) || !isSolid(a) || !isSolid(b))
            {
                continue;
            }
            float excess = std::fabs(getFighter(a).getX() - getFighter(b).getX()) - mSettings.maxSeparation;
            const int pair[2] = { a, b };
            for (int i = 0; i < 2 && excess > 0.0f; ++i)
            {
                Fighter& fighter = getFighter(pair[i]);
                float side = fighter.getX() >= getFighter(pair[1 - i]).getX() ? 1.0f : -1.0f;
                float away = (fighter.getX() - mSlots[pair[i]].before) * side;
                if (away > 0.0f)
                {
                    float pull = std::min(excess, away);
                    fighter.setX(fighter.getX() - side * pull);
                    excess -= pull;
                }
            }
        }
    }
}

void Arena::applyPulls()
{
    for (int slot = 0; slot < (int)mSlots.size(); ++slot)
    {
        if (!isActive(slot))
        {
            continue;
        }
        const MovePull* pPull = getFighter(slot).getActivePull();
        if (pPull == nullptr)
        {
            continue;
        }
        for (int other = 0; other < (int)mSlots.size(); ++other)
        {
            if (!opposed(slot, other) || getFighter(other).isDefeated())
            {
                continue;
            }
            Fighter& pulled = getFighter(other);
            float offset = pulled.getX() - getFighter(slot).getX();
            if (std::fabs(offset) <= pPull->range)
            {
                float step = std::min(pPull->speed, std::fabs(offset));
                pulled.setX(pulled.getX() - (offset > 0.0f ? step : -step));
            }
        }
    }
}

void Arena::handleRequests()
{
    for (int slot = 0; slot < (int)mSlots.size(); ++slot)
    {
        if (!isActive(slot))
        {
            continue;
        }
        Fighter& fighter = getFighter(slot);
        FighterRequests requests = fighter.takeRequests();
        if (requests.pProjectile != nullptr)
        {
            const ProjectileData& data = requests.pProjectile->projectile;
            Projectile projectile;
            projectile.owner = slot;
            projectile.team = mSlots[slot].team;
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
            mFreezeOwner = slot;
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

    // Projectiles from opposing teams cancel each other out
    std::vector<bool> gone(mProjectiles.size(), false);
    for (size_t a = 0; a < mProjectiles.size(); ++a)
    {
        for (size_t b = a + 1; b < mProjectiles.size(); ++b)
        {
            if (mProjectiles[a].team != mProjectiles[b].team && overlaps(mProjectiles[a].bounds(), mProjectiles[b].bounds()))
            {
                gone[a] = true;
                gone[b] = true;
                addContact(ContactEvent::Kind::Clash, 0);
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
    Fighter& attacker = getFighter(mGrab.attacker);
    Fighter& defender = getFighter(mGrab.defender);
    if (defender.takeThrowTech())
    {
        breakThrow(mGrab.attacker, mGrab.defender);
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
    addContact(ContactEvent::Kind::Hit, mGrab.hit.damage);
    const MoveData* pThrow = attacker.getGrabMove();
    recordStrike(mGrab.attacker, mGrab.defender, pThrow != nullptr ? pThrow->name : "throw", mGrab.hit.damage, false);
    mSlots[mGrab.defender].lastAttacker = mGrab.attacker;
    attacker.finishThrow();
    mHitstop = mGrab.hit.hitstop;
    startTracking(mGrab.attacker, mGrab.defender, false);
    mGrab.active = false;
}

void Arena::breakThrow(int a, int b)
{
    Fighter& first = getFighter(a);
    Fighter& second = getFighter(b);
    int side = first.getX() <= second.getX() ? -1 : 1;
    first.breakThrow(side);
    second.breakThrow(-side);
    mGrab.active = false;
    mTracking = false;
    ++mThrowTechs;
    addContact(ContactEvent::Kind::ThrowTech, 0);
}

Arena::HitEvent Arena::findHit(int attacker, int targetSlot) const
{
    const Fighter& striker = getFighter(attacker);
    const Fighter& target = getFighter(targetSlot);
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
                return HitEvent{ targetSlot, &pBox->hit, MoveKind::Throw, false, true };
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
                return HitEvent{ targetSlot, &pBox->hit, pMove->kind, target.canBlock(pBox->hit.guard), false };
            }
        }
    }
    return {};
}

void Arena::resolveHits()
{
    // Everything is checked before anything is applied, so two attacks landing on the same step trade
    int count = (int)mSlots.size();
    std::vector<std::vector<HitEvent>> hits(count);
    for (int attacker = 0; attacker < count; ++attacker)
    {
        for (int target = 0; target < count; ++target)
        {
            if (!opposed(attacker, target))
            {
                continue;
            }
            HitEvent event = findHit(attacker, target);
            if (event.pHit != nullptr && (!event.isThrow || hits[attacker].empty()))
            {
                hits[attacker].push_back(event);
            }
            if (event.isThrow)
            {
                break; // A throw only ever takes one fighter
            }
        }
    }

    auto throwOf = [&](int slot) -> const HitEvent* {
        return !hits[slot].empty() && hits[slot].front().isThrow ? &hits[slot].front() : nullptr;
    };
    for (int attacker = 0; attacker < count; ++attacker)
    {
        const HitEvent* pThrow = throwOf(attacker);
        if (pThrow == nullptr)
        {
            continue;
        }
        int target = pThrow->target;
        const HitEvent* pBack = throwOf(target);
        if (pBack != nullptr && pBack->target == attacker)
        {
            breakThrow(attacker, target);
            hits[attacker].clear();
            hits[target].clear();
            continue;
        }

        // A strike landing on the thrower beats the throw on the same step, as does a throw already in progress
        bool struck = mGrab.active;
        for (int other = 0; other < count && !struck; ++other)
        {
            for (const HitEvent& event : hits[other])
            {
                struck = struck || (!event.isThrow && event.target == attacker);
            }
        }
        if (struck)
        {
            hits[attacker].clear();
        }
    }

    std::vector<std::pair<size_t, int>> projectileHits;
    for (size_t index = 0; index < mProjectiles.size(); ++index)
    {
        const Projectile& projectile = mProjectiles[index];
        Rect bounds = projectile.bounds();
        for (int target = 0; target < count; ++target)
        {
            if (!isActive(target) || mSlots[target].team == projectile.team)
            {
                continue;
            }
            std::vector<Rect> hurtboxes = getFighter(target).getHurtboxes();
            bool touched = std::any_of(hurtboxes.begin(), hurtboxes.end(), [&](const Rect& hurt) { return overlaps(bounds, hurt); });
            if (touched)
            {
                projectileHits.push_back({ index, target });
                break;
            }
        }
    }

    // Each attacker's move, named before any hit lands, since a trade can knock an attacker out of it
    std::vector<std::string> moveNames(count);
    for (int attacker = 0; attacker < count; ++attacker)
    {
        const MoveData* pMove = isActive(attacker) ? getFighter(attacker).getCurrentMove() : nullptr;
        moveNames[attacker] = pMove != nullptr ? pMove->name : "attack";
    }

    int hitstop = 0;
    for (int attacker = 0; attacker < count; ++attacker)
    {
        if (hits[attacker].empty())
        {
            continue;
        }
        const HitEvent& first = hits[attacker].front();
        if (first.isThrow)
        {
            mGrab = Grab{ true, attacker, first.target, 0, *first.pHit };
            getFighter(attacker).startGrabbing();
            getFighter(first.target).becomeGrabbed();
            continue;
        }
        getFighter(attacker).onAttackConnected(*first.pHit, first.blocked);
        for (const HitEvent& event : hits[attacker])
        {
            recordStrike(attacker, event.target, moveNames[attacker], event.pHit->damage, event.blocked);
            getFighter(event.target).receiveHit(*event.pHit, event.kind, getFighter(attacker).getFacing(), event.blocked);
            addContact(event.blocked ? ContactEvent::Kind::Block : ContactEvent::Kind::Hit, event.pHit->damage);
            mSlots[event.target].lastAttacker = attacker;
            hitstop = std::max(hitstop, event.pHit->hitstop);
        }
        startTracking(attacker, first.target, first.blocked);
    }

    std::vector<bool> spent(mProjectiles.size(), false);
    for (const auto& entry : projectileHits)
    {
        const Projectile& projectile = mProjectiles[entry.first];
        Fighter& target = getFighter(entry.second);
        if (target.getState() == FighterState::Grabbed)
        {
            continue;
        }
        bool blocked = target.canBlock(projectile.hit.guard);
        if (isActive(projectile.owner))
        {
            getFighter(projectile.owner).onProjectileConnected(projectile.hit, blocked);
            mSlots[entry.second].lastAttacker = projectile.owner;
        }
        recordStrike(projectile.owner, entry.second, projectile.pMove != nullptr ? projectile.pMove->name : "projectile", projectile.hit.damage, blocked);
        target.receiveHit(projectile.hit, MoveKind::Special, projectile.facing, blocked);
        addContact(blocked ? ContactEvent::Kind::Block : ContactEvent::Kind::Hit, projectile.hit.damage);
        hitstop = std::max(hitstop, projectile.hit.hitstop);
        startTracking(projectile.owner, entry.second, blocked);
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

void Arena::startTracking(int attacker, int defender, bool blocked)
{
    mTracking = true;
    mTrackAttacker = attacker;
    mTrackDefender = defender;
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
    if (!isActive(mTrackAttacker) || !isActive(mTrackDefender))
    {
        mTracking = false;
        return;
    }
    ++mTrackFrames;
    if (mAttackerReady < 0 && getFighter(mTrackAttacker).wasActionableThisStep())
    {
        mAttackerReady = mTrackFrames;
    }
    if (mDefenderReady < 0 && getFighter(mTrackDefender).wasActionableThisStep())
    {
        mDefenderReady = mTrackFrames;
    }
    if (mAttackerReady >= 0 && mDefenderReady >= 0)
    {
        mAdvantage = Advantage{ true, mTrackBlocked, mDefenderReady - mAttackerReady };
        mTracking = false;
    }
}
