#pragma once

#include <algorithm>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "../fighters/Fighter.h"
#include "CopyPtr.h"

// Fighters on a stage, each on a team: moves them each step, keeps them apart and on screen, and resolves hits,
// blocks and hitstop between fighters of different teams. Fighters live in numbered slots that stay put, so a
// slot freed by a collected enemy can be filled by the next one.
class Arena
{
public:
    struct Settings
    {
        float stageWidth = 1536.0f;
        float maxSeparation = 340.0f; // How far apart opponents can get, so both stay on the 384-wide screen; 0 for no limit
        float startGap = 120.0f;
    };

    // A projectile in flight, moving `facing` along x each step until it hits, clashes or runs out
    struct Projectile
    {
        int owner = 0;
        int team = 0;
        float x = 0.0f;
        float y = 0.0f;
        int facing = 1;
        int age = 0;
        const MoveData* pMove = nullptr;
        HitData hit;

        Rect bounds() const;
    };

    // Frame advantage after the last hit or block: positive means the attacker can act first
    struct Advantage
    {
        bool valid = false;
        bool blocked = false;
        int frames = 0;
    };

    // Contact made this step, for sounds and effects
    struct ContactEvent
    {
        enum class Kind
        {
            Hit,
            Block,
            ThrowTech,
            Clash // Two projectiles cancelling out
        };

        Kind kind = Kind::Hit;
        int damage = 0;
    };

    // A hit or block from the latest step: who did it, to whom, and with what, for the play log
    struct Strike
    {
        int attacker = -1; // A slot, or -1 for something that isn't a fighter, like the boss
        int target = -1; // A slot, or -1 for the boss
        std::string attackerName;
        std::string targetName; // For the boss, the part that was hit
        std::string source; // The move, or the boss's attack
        int damage = 0;
        bool blocked = false;
    };

    // No fighters yet: add them with addFighter
    explicit Arena(Settings settings);

    // Two fighters facing each other on teams 0 and 1, for training and versus
    Arena(const CharacterData& first, const CharacterData& second);
    Arena(const CharacterData& first, const CharacterData& second, Settings settings);

    // Puts a fighter in the first free slot and returns that slot
    int addFighter(const CharacterData& data, float x, int facing, int team);

    // Frees a slot, along with the fighter's projectiles and any throw it was part of
    void removeFighter(int slot);

    // The two starting fighters back to their spots at full health; for the two-fighter form
    void reset();

    // Ends hitstop, super freeze, projectiles and throws, leaving every fighter where it is
    void clearEffects();

    // Keeps every fighter between these x positions, such as the edges of a locked screen
    void setBounds(float left, float right);
    float getBoundsLeft() const { return mLeft; }
    float getBoundsRight() const { return mRight; }

    // One input per slot; slots past the end of the list get no input
    void tick(const std::vector<InputFrame>& inputs);
    void tick(const InputFrame& firstInput, const InputFrame& secondInput);

    int getSlotCount() const { return (int)mSlots.size(); }
    bool isActive(int slot) const { return slot >= 0 && slot < (int)mSlots.size() && mSlots[slot].pFighter != nullptr; }
    int getTeam(int slot) const { return mSlots[slot].team; }
    Fighter& getFighter(int slot) { return *mSlots[slot].pFighter; }
    const Fighter& getFighter(int slot) const { return *mSlots[slot].pFighter; }

    // The closest opponent still in the fight, or -1 when there is none
    int findTarget(int slot) const;

    // A fighter that picks its own target, like the player among a crowd: it keeps facing the one it has rather than
    // turning to whoever is closest, and turns to an enemy behind by walking toward them for TURN_FRAMES while free
    // and not guarding. With nobody to face it faces the way it walks.
    void setChoosesTarget(int slot, bool choosesTarget);
    int getChosenTarget(int slot) const { return mSlots[slot].target; }
    static constexpr int TURN_FRAMES = 15;

    const Settings& getSettings() const { return mSettings; }
    int getHitstop() const { return mHitstop; }
    const Advantage& getAdvantage() const { return mAdvantage; }
    const std::vector<Projectile>& getProjectiles() const { return mProjectiles; }

    // While a super flashes everything stops; the owner is the fighter whose super it is
    int getSuperFreeze() const { return mFreeze; }
    int getFreezeOwner() const { return mFreezeOwner; }

    // Whether an attack or projectile from an opponent is on its way to this fighter
    bool isThreatened(int defender) const;

    // Fighters with no opponent face this point instead, such as a boss that isn't a fighter
    void setFocus(float x);
    void setFocus(int slot, float x); // Just for this fighter, ahead of the shared point
    void clearFocus();

    // Freezes the action, for hits landed by something other than a fighter
    void addHitstop(int frames) { mHitstop = std::max(mHitstop, frames); }

    // Hands over the contact from the last step, so each is only seen once; anything not taken is dropped
    std::vector<ContactEvent> takeContacts();
    void addContact(ContactEvent::Kind kind, int damage) { mContacts.push_back(ContactEvent{ kind, damage }); }

    // The hits and blocks from the latest step, and a count of steps, so a watcher can tell a new step from the last
    const std::vector<Strike>& getStrikes() const { return mStrikes; }
    void addStrike(Strike strike) { mStrikes.push_back(std::move(strike)); }
    long long getStep() const { return mStep; }

    // A projectile that hit something other than a fighter
    void removeProjectile(int index);

    // Counts every throw broken by a tech, so a display can notice a new one
    int getThrowTechs() const { return mThrowTechs; }

    // Everything the next step depends on, for rollback checksums and snapshots. Reading a snapshot back needs the
    // same fighters in the same slots; what happened in the last step (strikes and contacts) isn't included.
    template<typename V>
    void visitState(V& v);
    std::uint32_t checksum() const;

    // Which character is in each slot, as ids from toId; reading puts fresh fighters from fromId in any slot that
    // differs, so visitState can then fill them in. For arenas whose fighters come and go, like a stage's.
    template<typename V, typename ToId, typename FromId>
    void visitLayout(V& v, ToId toId, FromId fromId);

private:
    struct Slot
    {
        CopyPtr<Fighter> pFighter; // Copied with the arena, so a whole fight can be saved and restored for rollback
        int team = 0;
        int lastAttacker = -1;
        float before = 0.0f; // Position at the start of the step
        bool choosesTarget = false;
        bool hasFocus = false;
        float focusX = 0.0f;
        int target = -1;
        int turnFrames = 0; // Walking toward an enemy behind, before turning to them
    };

    struct HitEvent
    {
        int target = -1;
        const HitData* pHit = nullptr;
        MoveKind kind = MoveKind::Normal;
        bool blocked = false;
        bool isThrow = false;
    };

    struct Grab
    {
        bool active = false;
        int attacker = 0;
        int defender = 0;
        int frames = 0;
        HitData hit;
    };

    bool opposed(int a, int b) const;
    bool isSolid(int slot) const;
    int chooseTarget(int slot, const InputFrame& input);
    int findTargetOnSide(int slot, int side) const;
    void separatePushboxes();
    void separatePair(Fighter& a, Fighter& b);
    void clampToStage();
    void limitSeparation();
    void applyPulls();
    void handleRequests();
    void moveProjectiles();
    void updateGrab();
    void breakThrow(int a, int b);
    HitEvent findHit(int attacker, int target) const;
    void recordStrike(int attacker, int target, const std::string& source, int damage, bool blocked);
    void resolveHits();
    void startTracking(int attacker, int defender, bool blocked);
    void trackAdvantage();

    Settings mSettings;
    std::vector<Slot> mSlots;
    float mLeft = 0.0f;
    float mRight = 0.0f;
    int mHitstop = 0;
    int mFreeze = 0;
    int mFreezeOwner = 0;
    std::vector<Projectile> mProjectiles;
    std::vector<ContactEvent> mContacts;
    std::vector<Strike> mStrikes;
    long long mStep = 0;
    Grab mGrab;
    int mThrowTechs = 0;
    bool mHasFocus = false;
    float mFocusX = 0.0f;

    Advantage mAdvantage;
    bool mTracking = false;
    int mTrackAttacker = 0;
    int mTrackDefender = 1;
    bool mTrackBlocked = false;
    int mTrackFrames = 0;
    int mAttackerReady = -1;
    int mDefenderReady = -1;
};

template<typename V, typename ToId, typename FromId>
void Arena::visitLayout(V& v, ToId toId, FromId fromId)
{
    std::size_t size = mSlots.size();
    if constexpr (V::READING)
    {
        v.count(size);
        mSlots.resize(size);
    }
    else
    {
        v.count(size);
    }
    for (Slot& slot : mSlots)
    {
        int id = slot.pFighter != nullptr ? toId(&slot.pFighter->getData()) : -1;
        v.value(id);
        if constexpr (V::READING)
        {
            const CharacterData* pData = fromId(id);
            if (pData == nullptr)
            {
                slot.pFighter.reset();
            }
            else if (slot.pFighter == nullptr || &slot.pFighter->getData() != pData)
            {
                slot.pFighter = std::make_unique<Fighter>(*pData, 0.0f, 1);
            }
        }
    }
}

template<typename V>
void Arena::visitState(V& v)
{
    for (Slot& slot : mSlots)
    {
        bool present = slot.pFighter != nullptr;
        v.value(present);
        if (present && slot.pFighter != nullptr)
        {
            slot.pFighter->visitState(v);
        }
        v.value(slot.team);
        v.value(slot.lastAttacker);
        v.value(slot.before);
        v.value(slot.choosesTarget);
        v.value(slot.hasFocus);
        v.value(slot.focusX);
        v.value(slot.target);
        v.value(slot.turnFrames);
    }
    v.value(mLeft);
    v.value(mRight);
    v.value(mHitstop);
    v.value(mFreeze);
    v.value(mFreezeOwner);
    if constexpr (V::READING)
    {
        std::size_t size = 0;
        v.count(size);
        mProjectiles.assign(size, Projectile{});
    }
    else
    {
        v.count(mProjectiles.size());
    }
    for (Projectile& projectile : mProjectiles)
    {
        v.value(projectile.owner);
        v.value(projectile.team);
        v.value(projectile.x);
        v.value(projectile.y);
        v.value(projectile.facing);
        v.value(projectile.age);
        if (isActive(projectile.owner))
        {
            v.move(projectile.pMove, getFighter(projectile.owner).getData());
        }
        state::visitHit(v, projectile.hit);
    }
    v.value(mStep);
    v.value(mGrab.active);
    v.value(mGrab.attacker);
    v.value(mGrab.defender);
    v.value(mGrab.frames);
    state::visitHit(v, mGrab.hit);
    v.value(mThrowTechs);
    v.value(mHasFocus);
    v.value(mFocusX);
    v.value(mAdvantage.valid);
    v.value(mAdvantage.blocked);
    v.value(mAdvantage.frames);
    v.value(mTracking);
    v.value(mTrackAttacker);
    v.value(mTrackDefender);
    v.value(mTrackBlocked);
    v.value(mTrackFrames);
    v.value(mAttackerReady);
    v.value(mDefenderReady);
}
