#include "VersusMatch.h"

#include <algorithm>

namespace
{
    const float kPartnerGap = 40.0f; // How far apart partners start
}

VersusMatch::VersusMatch(const CharacterData& first, const CharacterData& second)
    : VersusMatch(std::vector<const CharacterData*>{ &first, &second }, std::vector<int>{ 0, 1 })
{
}

VersusMatch::VersusMatch(const std::vector<const CharacterData*>& players, const std::vector<int>& teams, MatchRules rules)
    : mArena(Arena::Settings{}), mTeams(teams), mRules(rules)
{
    mTeams.resize(std::min((int)players.size(), MAX_PLAYERS), 0);
    for (int player = 0; player < (int)mTeams.size(); ++player)
    {
        mTeams[player] = std::clamp(mTeams[player], 0, 1);
        mArena.addFighter(*players[player], 0.0f, mTeams[player] == 0 ? 1 : -1, mTeams[player]);
        if (mTeams.size() > 2)
        {
            mArena.setChoosesTarget(player, true); // With two to face, keep facing the one you picked
        }
    }
    start();
}

void VersusMatch::start()
{
    mWins = {};
    mRound = 1;
    mMatchWinner = DRAW;
    for (int player = 0; player < getPlayerCount(); ++player)
    {
        mArena.getFighter(player).setMeter(0);
        mLives[player] = mRules.lives;
        mRespawn[player] = 0;
    }
    startRound();
}

float VersusMatch::spawnX(int player) const
{
    // Partners side by side, the first of each team nearest the middle
    float center = mArena.getSettings().stageWidth / 2;
    int place = 0;
    for (int other = 0; other < player; ++other)
    {
        place += mTeams[other] == mTeams[player] ? 1 : 0;
    }
    float out = mArena.getSettings().startGap / 2 + kPartnerGap * (float)place;
    return mTeams[player] == 0 ? center - out : center + out;
}

void VersusMatch::placeFighters()
{
    for (int player = 0; player < getPlayerCount(); ++player)
    {
        Fighter& fighter = mArena.getFighter(player);
        int meter = fighter.getMeter();
        fighter.reset(spawnX(player), mTeams[player] == 0 ? 1 : -1);
        fighter.setMeter(meter);
    }
    mArena.clearEffects();
}

void VersusMatch::startRound()
{
    placeFighters();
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
    if (mRules.seconds <= 0)
    {
        return -1;
    }
    return (std::max(0, mRules.seconds * 60 - mRoundFrames) + 59) / 60;
}

bool VersusMatch::teamDown(int team) const
{
    for (int player = 0; player < getPlayerCount(); ++player)
    {
        if (mTeams[player] != team)
        {
            continue;
        }
        bool down = mRules.mode == MatchRules::Mode::Lives ? isOut(player) : mArena.getFighter(player).isDefeated();
        if (!down)
        {
            return false;
        }
    }
    return true;
}

float VersusMatch::teamHealth(int team) const
{
    float total = 0.0f;
    for (int player = 0; player < getPlayerCount(); ++player)
    {
        const Fighter& fighter = mArena.getFighter(player);
        if (mTeams[player] == team && !fighter.isDefeated())
        {
            total += (float)fighter.getHealth() / (float)fighter.getMaxHealth();
        }
    }
    return total;
}

int VersusMatch::teamLives(int team) const
{
    int total = 0;
    for (int player = 0; player < getPlayerCount(); ++player)
    {
        total += mTeams[player] == team ? std::max(0, mLives[player]) : 0;
    }
    return total;
}

void VersusMatch::updateLives()
{
    if (mRules.mode != MatchRules::Mode::Lives)
    {
        return;
    }
    for (int player = 0; player < getPlayerCount(); ++player)
    {
        Fighter& fighter = mArena.getFighter(player);
        if (mRespawn[player] > 0)
        {
            if (--mRespawn[player] == 0)
            {
                int meter = fighter.getMeter();
                fighter.reset(spawnX(player), mTeams[player] == 0 ? 1 : -1);
                fighter.setMeter(meter);
            }
            continue;
        }
        if (fighter.isDefeated() && mLives[player] > 0)
        {
            --mLives[player];
            mRespawn[player] = mLives[player] > 0 ? RESPAWN_FRAMES : 0;
        }
    }
}

void VersusMatch::finishRound(int winner)
{
    mRoundWinner = winner;
    if (mRules.mode == MatchRules::Mode::Rounds && winner != DRAW)
    {
        ++mWins[winner];
    }
    setPhase(Phase::RoundOver);
}

void VersusMatch::checkRoundOver()
{
    bool firstDown = teamDown(0);
    bool secondDown = teamDown(1);
    mTimeUp = !firstDown && !secondDown && mRules.seconds > 0 && mRoundFrames >= mRules.seconds * 60;
    if (!firstDown && !secondDown && !mTimeUp)
    {
        return;
    }
    if (mTimeUp)
    {
        if (mRules.mode == MatchRules::Mode::Lives && teamLives(0) != teamLives(1))
        {
            firstDown = teamLives(0) < teamLives(1);
            secondDown = !firstDown;
        }
        else
        {
            float first = teamHealth(0);
            float second = teamHealth(1);
            firstDown = first < second;
            secondDown = second < first;
        }
    }
    finishRound(firstDown == secondDown ? DRAW : (secondDown ? 0 : 1));
}

void VersusMatch::tick(const InputFrame& first, const InputFrame& second)
{
    tick(std::vector<InputFrame>{ first, second });
}

void VersusMatch::tick(const std::vector<InputFrame>& inputs)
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
    {
        if (mArena.getSuperFreeze() == 0)
        {
            ++mRoundFrames;
        }
        std::vector<InputFrame> playing(inputs.begin(), inputs.begin() + std::min(inputs.size(), mTeams.size()));
        for (int player = 0; player < (int)playing.size(); ++player)
        {
            if (mRespawn[player] > 0 || isOut(player))
            {
                playing[player] = InputFrame{};
            }
        }
        mArena.tick(playing);
        updateLives();
        checkRoundOver();
        break;
    }
    case Phase::RoundOver:
        mArena.tick(std::vector<InputFrame>{});
        if (mPhaseFrames < ROUND_OVER_FRAMES)
        {
            break;
        }
        if (mRules.mode == MatchRules::Mode::Lives)
        {
            mMatchWinner = mRoundWinner;
            setPhase(Phase::MatchOver);
            return;
        }
        for (int team = 0; team < 2; ++team)
        {
            if (mWins[team] >= mRules.roundsToWin)
            {
                mMatchWinner = team;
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

bool VersusMatch::isFrozen() const
{
    return mPhase != Phase::Fighting || mArena.getHitstop() > 0 || mArena.getSuperFreeze() > 0;
}

std::uint32_t VersusMatch::checksum() const
{
    state::Hasher hasher;
    const_cast<VersusMatch*>(this)->visitState(hasher); // The hasher only reads
    return hasher.get();
}

std::vector<std::uint8_t> VersusMatch::saveState() const
{
    state::Writer writer;
    const_cast<VersusMatch*>(this)->visitState(writer); // The writer only reads
    return std::move(writer.bytes());
}

bool VersusMatch::loadState(const std::vector<std::uint8_t>& bytes)
{
    VersusMatch copy = *this;
    state::Reader reader(bytes.data(), bytes.size());
    copy.visitState(reader);
    if (!reader.ok())
    {
        return false;
    }
    *this = copy;
    return true;
}
