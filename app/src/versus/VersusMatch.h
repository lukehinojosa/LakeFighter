#pragma once

#include <array>
#include <cstdint>
#include <vector>

#include "../combat/Arena.h"

// How a match is won: first to a number of rounds, or the last team with lives left. A time limit of 0 means none.
struct MatchRules
{
    enum class Mode : std::uint8_t
    {
        Rounds,
        Lives
    };

    Mode mode = Mode::Rounds;
    int roundsToWin = 3;
    int lives = 3;
    int seconds = 99;
};

// Players head to head on the beach in two teams, one on one or two on two, won by rounds or by lives with time-outs
// going to the team ahead. The whole match copies by value, so it can be saved and restored for rollback.
class VersusMatch
{
public:
    enum class Phase : std::uint8_t
    {
        RoundIntro, // The round's number, then the fight
        Fighting,
        RoundOver, // Showing who took the round, or the knockout that ended the match
        MatchOver
    };

    static constexpr int ROUNDS_TO_WIN = 3;
    static constexpr int ROUND_SECONDS = 99;
    static constexpr int ROUND_INTRO_FRAMES = 100;
    static constexpr int ROUND_OVER_FRAMES = 150;
    static constexpr int RESPAWN_FRAMES = 120;
    static constexpr int DRAW = -1;
    static constexpr int MAX_PLAYERS = 4;

    VersusMatch(const CharacterData& first, const CharacterData& second);

    // teams gives each player's team, 0 on the left or 1 on the right
    VersusMatch(const std::vector<const CharacterData*>& players, const std::vector<int>& teams, MatchRules rules = MatchRules{});

    VersusMatch(const VersusMatch&) = default;
    VersusMatch& operator=(const VersusMatch&) = default;

    // From the first round, with no wins, full lives and no meter
    void start();

    // One input per player; missing ones count as nothing held
    void tick(const std::vector<InputFrame>& inputs);
    void tick(const InputFrame& first, const InputFrame& second);

    Arena& getArena() { return mArena; }
    const Arena& getArena() const { return mArena; }
    const MatchRules& getRules() const { return mRules; }
    int getPlayerCount() const { return (int)mTeams.size(); }
    int getTeam(int player) const { return mTeams[player]; }
    Phase getPhase() const { return mPhase; }
    int getPhaseFrames() const { return mPhaseFrames; }
    int getRound() const { return mRound; }
    int getWins(int team) const { return mWins[team]; }
    int getLives(int player) const { return mLives[player]; }
    bool isOut(int player) const { return mRules.mode == MatchRules::Mode::Lives && mLives[player] <= 0; }
    int getRespawnFrames(int player) const { return mRespawn[player]; } // Counting down while knocked out with lives left
    int getRoundWinner() const { return mRoundWinner; } // A team, or DRAW
    int getMatchWinner() const { return mMatchWinner; } // A team once the match is over, else DRAW
    bool wasTimeUp() const { return mTimeUp; }
    int getSecondsLeft() const; // -1 with no time limit

    // Hitstop, a super's freeze or a pause between rounds: a moment where a skipped or doubled step won't show
    bool isFrozen() const;
    bool isOver() const { return mPhase == Phase::MatchOver; }

    // For rollback: a checksum to compare between machines, and a snapshot that puts another copy of the same
    // match (same players and rules) into exactly this state
    std::uint32_t checksum() const;
    std::vector<std::uint8_t> saveState() const;
    bool loadState(const std::vector<std::uint8_t>& bytes);

    template<typename V>
    void visitState(V& v);

private:
    void startRound();
    void placeFighters();
    void setPhase(Phase phase);
    void checkRoundOver();
    void updateLives();
    bool teamDown(int team) const;
    float teamHealth(int team) const;
    int teamLives(int team) const;
    void finishRound(int winner);
    float spawnX(int player) const;

    Arena mArena;
    std::vector<int> mTeams;
    MatchRules mRules;
    Phase mPhase = Phase::RoundIntro;
    int mPhaseFrames = 0;
    int mRound = 1;
    int mRoundFrames = 0;
    std::array<int, 2> mWins{};
    std::array<int, MAX_PLAYERS> mLives{};
    std::array<int, MAX_PLAYERS> mRespawn{};
    int mRoundWinner = DRAW;
    int mMatchWinner = DRAW;
    bool mTimeUp = false;
};

template<typename V>
void VersusMatch::visitState(V& v)
{
    mArena.visitState(v);
    v.value(mPhase);
    v.value(mPhaseFrames);
    v.value(mRound);
    v.value(mRoundFrames);
    v.value(mWins);
    v.value(mLives);
    v.value(mRespawn);
    v.value(mRoundWinner);
    v.value(mMatchWinner);
    v.value(mTimeUp);
}
