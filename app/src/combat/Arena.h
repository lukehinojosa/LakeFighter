#pragma once

#include <array>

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

private:
    struct HitEvent
    {
        const MoveData* pMove = nullptr;
        bool blocked = false;
    };

    void separatePushboxes();
    void clampToStage();
    void limitSeparation(const std::array<float, 2>& before);
    HitEvent findHit(int attacker) const;
    void resolveHits();
    void trackAdvantage();

    Settings mSettings;
    std::array<Fighter, 2> mFighters;
    int mHitstop = 0;

    Advantage mAdvantage;
    bool mTracking = false;
    int mTrackAttacker = 0;
    bool mTrackBlocked = false;
    int mTrackFrames = 0;
    int mAttackerReady = -1;
    int mDefenderReady = -1;
};
