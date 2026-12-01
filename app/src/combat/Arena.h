#pragma once

#include <array>
#include <vector>

#include "../fighters/Fighter.h"

// Two fighters on a stage: moves them each step, keeps them apart and on screen, and resolves hits, blocks and
// hitstop between them
class Arena
{
public:
    struct Settings
    {
        float stageWidth = 1536.0f;
        float maxSeparation = 340.0f; // How far apart the fighters can get, so both stay on the 384-wide screen
        float startGap = 120.0f;
    };

    // A projectile in flight, moving `facing` along x each step until it hits, clashes or runs out
    struct Projectile
    {
        int owner = 0;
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

    Arena(const CharacterData& first, const CharacterData& second);
    Arena(const CharacterData& first, const CharacterData& second, Settings settings);

    // Both fighters back to their starting spots at full health
    void reset();

    void tick(const InputFrame& firstInput, const InputFrame& secondInput);

    Fighter& getFighter(int index) { return mFighters[index]; }
    const Fighter& getFighter(int index) const { return mFighters[index]; }
    const Settings& getSettings() const { return mSettings; }
    int getHitstop() const { return mHitstop; }
    const Advantage& getAdvantage() const { return mAdvantage; }
    const std::vector<Projectile>& getProjectiles() const { return mProjectiles; }

    // While a super flashes everything stops; the owner is the fighter whose super it is
    int getSuperFreeze() const { return mFreeze; }
    int getFreezeOwner() const { return mFreezeOwner; }

    // Whether an attack or projectile from the other fighter is on its way to this one
    bool isThreatened(int defender) const;

    // Counts every throw broken by a tech, so a display can notice a new one
    int getThrowTechs() const { return mThrowTechs; }

private:
    struct HitEvent
    {
        const HitData* pHit = nullptr;
        MoveKind kind = MoveKind::Normal;
        bool blocked = false;
        bool isThrow = false;
    };

    struct Grab
    {
        bool active = false;
        int attacker = 0;
        int frames = 0;
        HitData hit;
    };

    void separatePushboxes();
    void clampToStage();
    void limitSeparation(const std::array<float, 2>& before);
    void applyPulls();
    void handleRequests();
    void moveProjectiles();
    void updateGrab();
    void breakThrow();
    HitEvent findHit(int attacker) const;
    void resolveHits();
    void startTracking(int attacker, bool blocked);
    void trackAdvantage();

    Settings mSettings;
    std::array<Fighter, 2> mFighters;
    int mHitstop = 0;
    int mFreeze = 0;
    int mFreezeOwner = 0;
    std::vector<Projectile> mProjectiles;
    Grab mGrab;
    int mThrowTechs = 0;

    Advantage mAdvantage;
    bool mTracking = false;
    int mTrackAttacker = 0;
    bool mTrackBlocked = false;
    int mTrackFrames = 0;
    int mAttackerReady = -1;
    int mDefenderReady = -1;
};
