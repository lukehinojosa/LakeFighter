#pragma once

#include <deque>
#include <string>
#include <vector>

#include "../input/InputTypes.h"

class Arena;
class Fighter;

// Drives the dojo's sensei. Every so often it shows one of the moves the player picked, walking into range first;
// the rest of the time it stands its ground and guards most of the attacks it sees coming, though not all.
class SenseiAI
{
public:
    static constexpr int REACTION = 3; // Frames before it sees what its student is doing, quicker than most jabs
    static constexpr float BLOCK_CHANCE = 0.7f; // Chance to guard each attack it sees coming
    static constexpr float RIGHT_HEIGHT = 0.85f; // Chance to guard low against lows and high against overheads
    static constexpr int MAX_APPROACH = 120; // Frames it walks toward its student before showing the move anyway
    static constexpr int STEP_BACK = 40; // Frames after a move it spends backing off to give its student room
    static constexpr float HOME_DISTANCE = 72.0f;

    explicit SenseiAI(unsigned seed);

    // Each choice is one move to show, given as its versions (light, medium, heavy) to pick from
    void setChoices(std::vector<std::vector<std::string>> choices);
    const std::vector<std::vector<std::string>>& getChoices() const { return mChoices; }

    // Frames between one move and the next
    void setInterval(int frames) { mInterval = frames; }

    void reset();
    InputFrame think(const Arena& arena, int self);

    // The move it's walking in to show or showing now, if any
    const std::string& getShowing() const { return mShowing; }

private:
    float roll(); // From 0 to 1
    float reachFor(const Fighter& me, const std::string& moveName) const; // How close it must be to show the move

    std::vector<std::vector<std::string>> mChoices;
    int mInterval = 90;
    unsigned mSeed;
    unsigned mRng;
    struct Seen
    {
        bool attacking = false;
        int guard = 0; // 0 mid, 1 low, 2 high
    };
    std::deque<Seen> mSeen;
    std::deque<InputFrame> mScript;
    std::string mShowing;
    std::string mPending; // Chosen and being walked toward
    int mWait = 0;
    int mApproach = 0;
    int mStepBack = 0;
    int mNext = 0; // Which choice comes next
    bool mSawAttack = false;
    bool mGuarding = false;
    bool mGuardLow = false;
};
