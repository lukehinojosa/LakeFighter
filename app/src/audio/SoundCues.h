#pragma once

#include <string>
#include <vector>

#include "../stage/StageDirector.h"

enum class MusicMood
{
    Background,
    Battle, // A rival or the boss
    Ending // The boss is beaten
};

MusicMood musicMoodFor(const StageDirector& director);

// Watches the game after each step and names the sounds that step should make. Nothing here plays them, so the
// simulation stays silent in tests.
class SoundCues
{
public:
    // Forgets everything seen, for a new fight or run
    void reset();

    // Call one of these after each step: the widest one that fits
    void watch(Arena& arena);
    void watch(Encounter& encounter);
    void watch(StageDirector& director);

    // The sounds since this was last asked, each named once
    std::vector<std::string> take();

private:
    struct SeenFighter
    {
        bool active = false;
        FighterState state = FighterState::Idle;
        const MoveData* pMove = nullptr;
        int moveFrame = 0;
        bool defeated = false;
        bool fullMeter = false;
    };

    struct SeenBoss
    {
        bool active = false;
        int phase = 1;
        HandState hands[TransectBoss::HAND_COUNT] = {};
        float escape = 0.0f;
        QuadratState quadrat = QuadratState::None;
        bool clipboardLanded = false;
    };

    void add(const std::string& name);
    void watchFighter(const Arena& arena, int slot);
    void watchBoss(const TransectBoss& boss);
    void watchPhase(const StageDirector& director);

    std::vector<std::string> mNames;
    std::vector<SeenFighter> mFighters; // By slot
    SeenBoss mBoss;
    bool mSeenPhase = false;
    StageDirector::Phase mPhase = StageDirector::Phase::Intro;
    int mContinueSeconds = 0;
    int mCollects = 0;
    int mReattaches = 0;
};
