#pragma once

#include <array>

#include "../combat/Arena.h"

// Two players head to head on the beach, in rounds: whoever takes three first wins the match. A round ends on a
// knockout, or when time runs out, going to whoever has more health left. Meter carries from round to round.
class VersusMatch
{
public:
    enum class Phase
    {
        RoundIntro, // The round's number, then the fight
        Fighting,
        RoundOver, // Showing who took the round
        MatchOver
    };

    static constexpr int ROUNDS_TO_WIN = 3;
    static constexpr int ROUND_SECONDS = 99;
    static constexpr int ROUND_INTRO_FRAMES = 100;
    static constexpr int ROUND_OVER_FRAMES = 150;
    static constexpr int DRAW = -1;

    VersusMatch(const CharacterData& first, const CharacterData& second);

    // From the first round, with no wins and no meter
    void start();

    void tick(const InputFrame& first, const InputFrame& second);

    Arena& getArena() { return mArena; }
    const Arena& getArena() const { return mArena; }
    Phase getPhase() const { return mPhase; }
    int getPhaseFrames() const { return mPhaseFrames; }
    int getRound() const { return mRound; }
    int getWins(int player) const { return mWins[player]; }
    int getRoundWinner() const { return mRoundWinner; } // 0 or 1, or DRAW
    int getMatchWinner() const { return mMatchWinner; } // 0 or 1 once the match is over, else DRAW
    bool wasTimeUp() const { return mTimeUp; }
    int getSecondsLeft() const;

private:
    void startRound();
    void setPhase(Phase phase);
    void checkRoundOver();

    Arena mArena;
    Phase mPhase = Phase::RoundIntro;
    int mPhaseFrames = 0;
    int mRound = 1;
    int mRoundFrames = 0;
    std::array<int, 2> mWins{};
    int mRoundWinner = DRAW;
    int mMatchWinner = DRAW;
    bool mTimeUp = false;
};
