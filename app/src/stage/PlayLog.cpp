#include "PlayLog.h"

#include <algorithm>
#include <cstdio>
#include <sstream>
#include <utility>

#include "StageDirector.h"

namespace
{
    using Phase = StageDirector::Phase;

    std::string inSeconds(int frames)
    {
        char text[32];
        std::snprintf(text, sizeof(text), "%.1f s", frames / 60.0);
        return text;
    }

    std::string runClock(int frames)
    {
        int total = frames / 60;
        char text[32];
        std::snprintf(text, sizeof(text), "%d:%02d", total / 60, total % 60);
        return text;
    }

    // Biggest first, by the value the order picks
    template <typename Value, typename Key>
    std::vector<std::pair<std::string, Value>> sorted(const std::map<std::string, Value>& entries, Key key)
    {
        std::vector<std::pair<std::string, Value>> list(entries.begin(), entries.end());
        std::stable_sort(list.begin(), list.end(), [&](const auto& a, const auto& b) { return key(a.second) > key(b.second); });
        return list;
    }

    void writeTallies(std::ostringstream& out, const std::string& title, const std::map<std::string, PlayLog::Tally>& tallies)
    {
        if (tallies.empty())
        {
            return;
        }
        out << "  " << title << ":\n";
        for (const auto& entry : sorted(tallies, [](const PlayLog::Tally& tally) { return tally.damage; }))
        {
            out << "    " << entry.first << ": " << entry.second.hits << (entry.second.hits == 1 ? " hit, " : " hits, ") << entry.second.damage
                << " damage\n";
        }
    }

    void writeMoves(std::ostringstream& out, const std::string& title, const std::map<std::string, PlayLog::MoveUse>& moves)
    {
        if (moves.empty())
        {
            return;
        }
        out << "  " << title << ":\n";
        for (const auto& entry : sorted(moves, [](const PlayLog::MoveUse& use) { return use.used; }))
        {
            const PlayLog::MoveUse& use = entry.second;
            out << "    " << entry.first << ": used " << use.used << ", hit " << use.hits << ", blocked " << use.blocked << ", " << use.damage
                << " damage\n";
        }
    }
}

bool PlayLog::observe(const StageDirector& director)
{
    Phase phase = director.getPhase();
    bool changed = (int)phase != mLastPhase;
    bool worthSaving = false;
    if (mEnding.empty())
    {
        ++mFrames;
    }

    // The step's hits go to the part they happened in, even the one that ends it. Health is kept from the steps
    // still inside the part, since the step that starts a duel also refills it.
    if (mOpen)
    {
        watchFighting(director);
        if (!changed)
        {
            mParts.back().healthEnd = std::max(0, director.getEncounter().getArena().getFighter(Encounter::PLAYER).getHealth());
        }
    }

    if (changed)
    {
        Phase last = (Phase)mLastPhase;
        if (phase == Phase::Defeated)
        {
            ++mKnockouts;
        }
        if (mOpen)
        {
            if (phase == Phase::Defeated)
            {
                close(director, "knocked out");
            }
            else if (last == Phase::Dueling && phase == Phase::RoundOver)
            {
                StageDirector::RoundResult result = director.getRoundResult();
                std::string outcome = result == StageDirector::RoundResult::PlayerWon ? "won" : result == StageDirector::RoundResult::RivalWon ? "lost" : "draw";
                close(director, director.wasTimeUp() ? outcome + " on time" : outcome);
            }
            else if (last == Phase::BossFight && phase == Phase::BossDown)
            {
                close(director, "beat the boss");
            }
            else if (last == Phase::Fighting && phase != Phase::Fighting)
            {
                close(director, "cleared");
            }
            else
            {
                close(director, "left");
            }
            worthSaving = true;
        }

        std::string stage = "Stage " + std::to_string(director.getStageIndex() + 1);
        if (phase == Phase::Fighting)
        {
            open(director, stage + " screen " + std::to_string(director.getScreenIndex() + 1), true);
        }
        else if (phase == Phase::Dueling)
        {
            open(director, stage + " rival round " + std::to_string(director.getRound()), false);
        }
        else if (phase == Phase::BossFight)
        {
            mBossPhase = director.getBoss().getPhase();
            open(director, stage + " boss phase " + std::to_string(mBossPhase), false);
        }
        else if (phase == Phase::Complete || phase == Phase::GameOver)
        {
            mEnding = phase == Phase::Complete ? "finished the game" : "game over";
            worthSaving = true;
        }
    }
    else if (mOpen && phase == Phase::BossFight && director.getBoss().getPhase() != mBossPhase)
    {
        close(director, "phase cleared");
        mBossPhase = director.getBoss().getPhase();
        open(director, "Stage " + std::to_string(director.getStageIndex() + 1) + " boss phase " + std::to_string(mBossPhase), false);
        worthSaving = true;
    }
    mLastPhase = (int)phase;
    return worthSaving;
}

void PlayLog::open(const StageDirector& director, const std::string& label, bool screen)
{
    const Arena& arena = director.getEncounter().getArena();
    const Fighter& player = arena.getFighter(Encounter::PLAYER);
    Part part;
    part.label = label;
    part.attempt = ++mAttempts[label];
    part.healthStart = player.getHealth();
    part.healthEnd = player.getHealth();
    part.maxHealth = player.getMaxHealth();
    part.screen = screen;
    mParts.push_back(std::move(part));
    mOpen = true;
    mLastStep = arena.getStep();
    mLastMoves = player.getMovesStarted();
    mTallyCollected = director.getTally().collected;
    mTallyReattached = director.getTally().reattached;
    if (director.isBossStage())
    {
        mLastGrabs = director.getBoss().getGrabsCaught();
        mLastEscapes = director.getBoss().getGrabsEscaped();
    }
}

void PlayLog::close(const StageDirector& director, const std::string& outcome)
{
    const Encounter& encounter = director.getEncounter();
    Part& part = mParts.back();
    part.outcome = outcome;
    if (outcome == "knocked out")
    {
        part.healthEnd = 0;
    }
    if (part.screen && outcome == "cleared")
    {
        // Banked into the tally by now, and the encounter may already be set up for the duel
        part.collected = director.getTally().collected - mTallyCollected;
        part.reattached = director.getTally().reattached - mTallyReattached;
    }
    else if (part.screen)
    {
        part.collected = encounter.getCollected() + encounter.getJuvenilesCollected();
        part.reattached = encounter.getReattaches();
    }
    mOpen = false;
}

void PlayLog::watchFighting(const StageDirector& director)
{
    const Arena& arena = director.getEncounter().getArena();
    Part& part = mParts.back();
    ++part.frames;
    if (arena.getStep() != mLastStep)
    {
        mLastStep = arena.getStep();
        for (const Arena::Strike& strike : arena.getStrikes())
        {
            if (strike.target == Encounter::PLAYER)
            {
                if (strike.blocked)
                {
                    ++part.blocks;
                }
                else
                {
                    Tally& tally = part.hurtBy[strike.attackerName + ": " + strike.source];
                    ++tally.hits;
                    tally.damage += strike.damage;
                }
            }
            else if (strike.attacker == Encounter::PLAYER)
            {
                MoveUse& use = part.moves[strike.source];
                if (strike.blocked)
                {
                    ++use.blocked;
                    continue;
                }
                ++use.hits;
                use.damage += strike.damage;
                if (strike.target < 0)
                {
                    Tally& tally = part.bossPartsHit[strike.targetName];
                    ++tally.hits;
                    tally.damage += strike.damage;
                }
            }
        }
    }

    const Fighter& player = arena.getFighter(Encounter::PLAYER);
    if (player.getMovesStarted() != mLastMoves)
    {
        mLastMoves = player.getMovesStarted();
        if (player.getLastMove() != nullptr)
        {
            ++part.moves[player.getLastMove()->name].used;
        }
    }
    if (director.isBossStage())
    {
        const TransectBoss& boss = director.getBoss();
        part.grabsCaught += boss.getGrabsCaught() - mLastGrabs;
        part.grabsEscaped += boss.getGrabsEscaped() - mLastEscapes;
        mLastGrabs = boss.getGrabsCaught();
        mLastEscapes = boss.getGrabsEscaped();
    }
}

std::string PlayLog::toText() const
{
    std::ostringstream out;
    out << "Lake Fighter play log\n";
    out << "Run time " << runClock(mFrames) << ", knocked out " << mKnockouts << (mKnockouts == 1 ? " time" : " times") << ", "
        << (mEnding.empty() ? "still going" : mEnding) << "\n";

    std::map<std::string, MoveUse> allMoves;
    std::map<std::string, Tally> allHurt;
    for (const Part& part : mParts)
    {
        out << "\n" << part.label;
        if (part.attempt > 1)
        {
            out << " (try " << part.attempt << ")";
        }
        out << ": " << (part.outcome.empty() ? "in progress" : part.outcome) << " after " << inSeconds(part.frames) << "\n";
        if (!part.outcome.empty())
        {
            out << "  Health " << part.healthStart << " to " << part.healthEnd << " of " << part.maxHealth;
            if (part.screen)
            {
                out << ", collected " << part.collected << ", " << part.reattached << " reattached";
            }
            out << "\n";
        }
        if (part.blocks > 0)
        {
            out << "  Blocked " << part.blocks << (part.blocks == 1 ? " attack\n" : " attacks\n");
        }
        if (part.grabsCaught > 0)
        {
            out << "  Grabbed " << part.grabsCaught << (part.grabsCaught == 1 ? " time" : " times") << ", escaped " << part.grabsEscaped << "\n";
        }
        writeTallies(out, "Hurt by", part.hurtBy);
        writeMoves(out, "Moves", part.moves);
        writeTallies(out, "Hits on the boss", part.bossPartsHit);

        for (const auto& entry : part.moves)
        {
            MoveUse& use = allMoves[entry.first];
            use.used += entry.second.used;
            use.hits += entry.second.hits;
            use.blocked += entry.second.blocked;
            use.damage += entry.second.damage;
        }
        for (const auto& entry : part.hurtBy)
        {
            allHurt[entry.first].hits += entry.second.hits;
            allHurt[entry.first].damage += entry.second.damage;
        }
    }

    if (!mParts.empty())
    {
        out << "\nWhole run\n";
        writeMoves(out, "Moves", allMoves);
        writeTallies(out, "Hurt by", allHurt);
    }
    return out.str();
}
