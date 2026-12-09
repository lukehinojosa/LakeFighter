#pragma once

#include <map>
#include <string>
#include <vector>

class StageDirector;

// Watches an arcade run and writes down what happened, for tuning the difficulty: each screen, rival round and boss
// phase with how long it took and how it ended, what hurt the player, and the moves they used and what those landed.
class PlayLog
{
public:
    // Call after every tick of the director. Returns true when something finished that is worth saving.
    bool observe(const StageDirector& director);

    // The whole log so far as plain text, newest part last
    std::string toText() const;

    struct MoveUse
    {
        int used = 0;
        int hits = 0;
        int blocked = 0;
        int damage = 0; // Dealt by the hits that landed
    };

    struct Tally
    {
        int hits = 0;
        int damage = 0;
    };

    // One screen, rival round or boss phase, from the first frame of fighting to how it ended
    struct Part
    {
        std::string label; // Such as "Stage 2 screen 3", "Stage 3 rival round 1", "Stage 4 boss phase 2"
        int attempt = 1;
        int frames = 0;
        std::string outcome; // Empty while it is still going
        int healthStart = 0;
        int healthEnd = 0;
        int maxHealth = 0;
        int collected = 0;
        int reattached = 0;
        int blocks = 0; // Enemy attacks the player guarded
        int grabsCaught = 0;
        int grabsEscaped = 0;
        std::map<std::string, Tally> hurtBy; // "Who: attack"
        std::map<std::string, MoveUse> moves;
        std::map<std::string, Tally> bossPartsHit; // What the player hit on the boss
        bool screen = false; // A screen of a wave, which has mussels to collect
    };

    const std::vector<Part>& getParts() const { return mParts; }
    int getKnockouts() const { return mKnockouts; }

private:
    void open(const StageDirector& director, const std::string& label, bool screen);
    void close(const StageDirector& director, const std::string& outcome);
    void watchFighting(const StageDirector& director);

    std::vector<Part> mParts;
    bool mOpen = false;
    std::map<std::string, int> mAttempts; // By label
    int mLastPhase = -1;
    int mBossPhase = 0;
    long long mLastStep = -1;
    int mLastMoves = -1;
    int mLastGrabs = 0;
    int mLastEscapes = 0;
    int mTallyCollected = 0; // The stage tally as the part opened, since a cleared screen is banked into it
    int mTallyReattached = 0;
    int mKnockouts = 0;
    int mFrames = 0; // Of the whole run
    std::string mEnding; // How the run ended, once it has
};
