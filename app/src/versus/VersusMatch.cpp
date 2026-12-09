#include "VersusMatch.h"

#include <algorithm>

VersusMatch::VersusMatch(const CharacterData& first, const CharacterData& second) : mArena(first, second)
{
    start();
}

void VersusMatch::start()
{
    mWins = {};
    mRound = 1;
    mMatchWinner = DRAW;
    mArena.reset();
    for (int player = 0; player < 2; ++player)
    {
        mArena.getFighter(player).setMeter(0);
    }
    startRound();
}

void VersusMatch::startRound()
{
    std::array<int, 2> meters{ mArena.getFighter(0).getMeter(), mArena.getFighter(1).getMeter() };
    mArena.reset();
    for (int player = 0; player < 2; ++player)
    {
        mArena.getFighter(player).setMeter(meters[player]);
    }
    mRoundFrames = 0;
    mRoundWinner = DRAW;
    mTimeUp = false;
    setPhase(Phase::RoundIntro);
}

void VersusMatch::setPhase(Phase phase)
{
    mPhase = phase;
    mPhaseFrames = 0;
}

int VersusMatch::getSecondsLeft() const
{
    return (std::max(0, ROUND_SECONDS * 60 - mRoundFrames) + 59) / 60;
}

void VersusMatch::checkRoundOver()
{
    const Fighter& first = mArena.getFighter(0);
    const Fighter& second = mArena.getFighter(1);
    bool firstDown = first.isDefeated();
    bool secondDown = second.isDefeated();
    mTimeUp = !firstDown && !secondDown && mRoundFrames >= ROUND_SECONDS * 60;
    if (!firstDown && !secondDown && !mTimeUp)
    {
        return;
    }
    if (mTimeUp)
    {
        float firstShare = (float)first.getHealth() / (float)first.getMaxHealth();
        float secondShare = (float)second.getHealth() / (float)second.getMaxHealth();
        firstDown = firstShare < secondShare;
        secondDown = secondShare < firstShare;
    }
    mRoundWinner = firstDown == secondDown ? DRAW : (secondDown ? 0 : 1);
    if (mRoundWinner != DRAW)
    {
        ++mWins[mRoundWinner];
    }
    setPhase(Phase::RoundOver);
}

void VersusMatch::tick(const InputFrame& first, const InputFrame& second)
{
    ++mPhaseFrames;
    switch (mPhase)
    {
    case Phase::RoundIntro:
        mArena.tick(std::vector<InputFrame>{});
        if (mPhaseFrames >= ROUND_INTRO_FRAMES)
        {
            setPhase(Phase::Fighting);
        }
        break;
    case Phase::Fighting:
        if (mArena.getSuperFreeze() == 0)
        {
            ++mRoundFrames;
        }
        mArena.tick(std::vector<InputFrame>{ first, second });
        checkRoundOver();
        break;
    case Phase::RoundOver:
        mArena.tick(std::vector<InputFrame>{});
        if (mPhaseFrames < ROUND_OVER_FRAMES)
        {
            break;
        }
        for (int player = 0; player < 2; ++player)
        {
            if (mWins[player] >= ROUNDS_TO_WIN)
            {
                mMatchWinner = player;
                setPhase(Phase::MatchOver);
                return;
            }
        }
        ++mRound;
        startRound();
        break;
    case Phase::MatchOver:
        mArena.tick(std::vector<InputFrame>{});
        break;
    }
}
