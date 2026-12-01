#include "StageDirector.h"

#include <algorithm>
#include <cmath>

namespace
{
    const float kStartOffset = 96.0f; // Where the player stands as a stage or a continued screen starts
}

StageDirector::StageDirector(const CharacterData& player, const std::vector<StageData>& stages,
                             const std::map<std::string, const CharacterData*>& enemies, unsigned seed)
    : mPlayer(player), mStages(stages), mEnemies(enemies), mSeed(seed)
{
    mEncounter = std::make_unique<Encounter>(mPlayer, EncounterSettings{}, mSeed);
    start();
}

void StageDirector::start()
{
    mRunScore = 0;
    mRunCollected = 0;
    mContinuesLeft = CONTINUES;
    mEncounter->reset();
    if (mStages.empty())
    {
        setPhase(Phase::Complete);
        return;
    }
    enterStage(0, false);
}

float StageDirector::screenLeft(int screen) const
{
    return getStage().start + SCREEN_WIDTH * (float)screen;
}

EncounterSettings StageDirector::screenSettings(int screen) const
{
    const StageData& stage = getStage();
    const ScreenData& data = stage.screens[screen];
    EncounterSettings settings;
    settings.left = screenLeft(screen);
    settings.right = settings.left + SCREEN_WIDTH;
    for (const std::string& name : data.enemies)
    {
        auto found = mEnemies.find(name);
        if (found != mEnemies.end() && found->second != nullptr)
        {
            settings.enemies.push_back(found->second);
        }
    }
    settings.quota = (int)settings.enemies.size();
    settings.maxOnScreen = data.maxOnScreen;
    settings.attackers = data.attackers;
    settings.spawnDelay = stage.spawnDelay;
    settings.reattachFrames = stage.reattachFrames;
    settings.reattachHealth = stage.reattachHealth;
    settings.tier = stage.tier;
    auto juvenile = mEnemies.find(stage.juvenile);
    if (!stage.juvenile.empty() && juvenile != mEnemies.end())
    {
        settings.juvenile = juvenile->second;
        settings.juvenileEvery = stage.juvenileEvery;
    }
    return settings;
}

void StageDirector::enterStage(int stage, bool heal)
{
    Fighter& player = mEncounter->getArena().getFighter(Encounter::PLAYER);
    int health = player.getHealth();
    int meter = player.getMeter();
    mStage = stage;
    mStageBanked = false;
    mTally = StageTally{};
    player.reset(screenLeft(0) + kStartOffset, 1);
    if (heal)
    {
        int gift = (int)std::lround(player.getMaxHealth() * getStage().heal);
        player.setHealth(std::min(player.getMaxHealth(), health + gift));
        player.setMeter(meter);
    }
    beginScreen(0);
    setPhase(Phase::Intro);
}

void StageDirector::beginScreen(int screen)
{
    mScreen = screen;
    mScreenFrames = 0;
    mScreenBanked = false;
    mEncounter->startScreen(screenSettings(screen));
    mCameraX = screenLeft(screen);
    mScreenMeter = mEncounter->getArena().getFighter(Encounter::PLAYER).getMeter();
}

void StageDirector::bankScreen()
{
    mTally.collected += mEncounter->getCollected() + mEncounter->getJuvenilesCollected();
    mTally.reattached += mEncounter->getReattaches();
    mTally.stageScore += mEncounter->getScore();
    mScreenBanked = true;
}

void StageDirector::finishStage()
{
    mTally.healthBonus = mEncounter->getArena().getFighter(Encounter::PLAYER).getHealth();
    mTally.cleanBonus = mTally.reattached == 0 ? CLEAN_BONUS : 0;
    mRunScore += mTally.stageScore + mTally.healthBonus + mTally.cleanBonus;
    mRunCollected += mTally.collected;
    mStageBanked = true;
    setPhase(Phase::StageClear);
}

void StageDirector::setPhase(Phase phase)
{
    mPhase = phase;
    mPhaseFrames = 0;
}

void StageDirector::tick(const InputFrame& input)
{
    ++mPhaseFrames;
    switch (mPhase)
    {
    case Phase::Intro:
        if (mPhaseFrames >= INTRO_FRAMES)
        {
            setPhase(Phase::Fighting);
        }
        break;
    case Phase::Fighting:
        ++mScreenFrames;
        mEncounter->tick(input);
        if (mEncounter->isPlayerDefeated())
        {
            setPhase(Phase::Defeated);
        }
        else if (mEncounter->isCleared())
        {
            bankScreen();
            if (mScreen + 1 < (int)getStage().screens.size())
            {
                setPhase(Phase::Moving);
            }
            else
            {
                finishStage();
            }
        }
        break;
    case Phase::Moving:
    {
        mEncounter->tick(input);
        float next = screenLeft(mScreen + 1);
        float playerX = mEncounter->getArena().getFighter(Encounter::PLAYER).getX();
        mCameraX = std::max(mCameraX, std::min(next, playerX - SCREEN_WIDTH / 2)); // The camera only ever moves on
        if (mCameraX >= next)
        {
            beginScreen(mScreen + 1);
            setPhase(Phase::Fighting);
        }
        else
        {
            mEncounter->setBounds(mCameraX, next + SCREEN_WIDTH);
        }
        break;
    }
    case Phase::Defeated:
        mEncounter->tick(InputFrame{});
        if (mPhaseFrames >= DEFEAT_FRAMES)
        {
            setPhase(mContinuesLeft > 0 ? Phase::Continue : Phase::GameOver);
        }
        break;
    case Phase::Continue:
        mEncounter->tick(InputFrame{});
        if (mPhaseFrames >= CONTINUE_FRAMES)
        {
            giveUp();
        }
        break;
    case Phase::StageClear:
        mEncounter->tick(InputFrame{});
        if (mPhaseFrames >= STAGE_CLEAR_FRAMES)
        {
            advance();
        }
        break;
    case Phase::GameOver:
    case Phase::Complete:
        break;
    }
}

void StageDirector::continueRun()
{
    if (mPhase != Phase::Continue)
    {
        return;
    }
    --mContinuesLeft;
    Fighter& player = mEncounter->getArena().getFighter(Encounter::PLAYER);
    player.reset(screenLeft(mScreen) + kStartOffset, 1);
    player.setMeter(mScreenMeter);
    beginScreen(mScreen);
    setPhase(Phase::Fighting);
}

void StageDirector::giveUp()
{
    if (mPhase == Phase::Continue)
    {
        setPhase(Phase::GameOver);
    }
}

void StageDirector::advance()
{
    if (mPhase != Phase::StageClear || mPhaseFrames < TALLY_FRAMES)
    {
        return;
    }
    if (mStage + 1 < (int)mStages.size())
    {
        enterStage(mStage + 1, true);
    }
    else
    {
        setPhase(Phase::Complete);
    }
}

int StageDirector::getScore() const
{
    int score = mRunScore;
    if (!mStageBanked)
    {
        score += mTally.stageScore;
    }
    if (!mScreenBanked)
    {
        score += mEncounter->getScore();
    }
    return score;
}

int StageDirector::getTotalCollected() const
{
    int collected = mRunCollected;
    if (!mStageBanked)
    {
        collected += mTally.collected;
    }
    if (!mScreenBanked)
    {
        collected += mEncounter->getCollected() + mEncounter->getJuvenilesCollected();
    }
    return collected;
}

int StageDirector::getContinueSeconds() const
{
    if (mPhase != Phase::Continue)
    {
        return 0;
    }
    return std::max(0, CONTINUE_FRAMES - 1 - mPhaseFrames) / 60;
}
