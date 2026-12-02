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

void StageDirector::start(int firstStage)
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
    enterStage(std::clamp(firstStage, 0, (int)mStages.size() - 1), false);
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
    settings.collectHeal = stage.collectHeal;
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
    mInDuel = false;
    mTally = StageTally{};
    player.reset(screenLeft(0) + kStartOffset, 1);
    if (heal)
    {
        int gift = (int)std::lround(player.getMaxHealth() * getStage().heal);
        player.setHealth(std::min(player.getMaxHealth(), health + gift));
        player.setMeter(meter);
    }
    beginScreen(0);
    mBoss.reset();
    mEncounter->getArena().clearFocus();
    if (getStage().hasBoss)
    {
        EncounterSettings settings = screenSettings(0);
        mBoss = std::make_unique<TransectBoss>(mEncounter->getArena(), Encounter::PLAYER, getStage().boss, settings.left, settings.right,
                                               mSeed + (unsigned)stage);
    }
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
    mRunScore += mTally.stageScore + mTally.healthBonus + mTally.cleanBonus + mTally.rivalBonus + mTally.bossBonus;
    mInDuel = false;
    mRunCollected += mTally.collected;
    mStageBanked = true;
    setPhase(Phase::StageClear);
}

const CharacterData* StageDirector::findRival() const
{
    const std::string& name = getStage().finale.rival;
    auto found = mEnemies.find(name);
    return name.empty() || found == mEnemies.end() ? nullptr : found->second;
}

void StageDirector::beginMatch()
{
    mInDuel = true;
    mRound = 1;
    mPlayerWins = 0;
    mRivalWins = 0;
    mRivalMeter = 0;
    mScreenMeter = mEncounter->getArena().getFighter(Encounter::PLAYER).getMeter();
    startRound();
}

void StageDirector::startRound()
{
    // Both start each round at full health; meter carries over
    Fighter& player = mEncounter->getArena().getFighter(Encounter::PLAYER);
    int meter = player.getMeter();
    player.reset(player.getX(), 1);
    player.setMeter(meter);
    EncounterSettings settings = screenSettings(mScreen);
    settings.tier = getStage().finale.tier;
    mRivalSlot = mEncounter->startDuel(settings, *findRival());
    mEncounter->getArena().getFighter(mRivalSlot).setMeter(mRivalMeter);
    mRoundFrames = 0;
    mRoundResult = RoundResult::None;
    mTimeUp = false;
    setPhase(Phase::RoundIntro);
}

void StageDirector::endRound()
{
    const Fighter& player = mEncounter->getArena().getFighter(Encounter::PLAYER);
    const Fighter& rival = mEncounter->getArena().getFighter(mRivalSlot);
    bool playerDown = player.isDefeated();
    bool rivalDown = rival.isDefeated();
    mTimeUp = !playerDown && !rivalDown && mRoundFrames >= getStage().finale.roundSeconds * 60;
    if (!playerDown && !rivalDown && !mTimeUp)
    {
        return;
    }
    if (mTimeUp)
    {
        // Whoever has more of their health left takes it
        float playerShare = (float)player.getHealth() / (float)player.getMaxHealth();
        float rivalShare = (float)rival.getHealth() / (float)rival.getMaxHealth();
        playerDown = playerShare < rivalShare;
        rivalDown = rivalShare < playerShare;
    }
    if (playerDown == rivalDown)
    {
        mRoundResult = RoundResult::Draw;
    }
    else if (rivalDown)
    {
        mRoundResult = RoundResult::PlayerWon;
        ++mPlayerWins;
    }
    else
    {
        mRoundResult = RoundResult::RivalWon;
        ++mRivalWins;
    }
    mRivalMeter = rival.getMeter();
    setPhase(Phase::RoundOver);
}

int StageDirector::getRoundSecondsLeft() const
{
    if (!mInDuel)
    {
        return 0;
    }
    int total = getStage().finale.roundSeconds * 60;
    return (std::max(0, total - mRoundFrames) + 59) / 60;
}

void StageDirector::setPhase(Phase phase)
{
    mPhase = phase;
    mPhaseFrames = 0;
}

void StageDirector::tickWorld(const InputFrame& input)
{
    if (mBoss)
    {
        mBoss->tick(input);
    }
    else
    {
        mEncounter->tick(input);
    }
}

void StageDirector::tick(const InputFrame& input)
{
    ++mPhaseFrames;
    switch (mPhase)
    {
    case Phase::Intro:
        if (mPhaseFrames >= INTRO_FRAMES)
        {
            setPhase(mBoss ? Phase::BossFight : Phase::Fighting);
        }
        break;
    case Phase::BossFight:
        ++mScreenFrames;
        mBoss->tick(input);
        if (mEncounter->isPlayerDefeated())
        {
            setPhase(Phase::Defeated);
        }
        else if (mBoss->isDefeated())
        {
            setPhase(Phase::BossDown);
        }
        break;
    case Phase::BossDown:
        mBoss->tick(InputFrame{});
        if (mPhaseFrames >= BOSS_DOWN_FRAMES)
        {
            mTally.bossBonus = BOSS_BONUS;
            finishStage();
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
            else if (findRival() != nullptr)
            {
                beginMatch();
            }
            else
            {
                finishStage();
            }
        }
        break;
    case Phase::RoundIntro:
        if (mPhaseFrames >= getRoundIntroFrames())
        {
            setPhase(Phase::Dueling);
        }
        break;
    case Phase::Dueling:
        if (mEncounter->getArena().getSuperFreeze() == 0)
        {
            ++mRoundFrames;
        }
        mEncounter->tick(input);
        endRound();
        break;
    case Phase::RoundOver:
        mEncounter->tick(InputFrame{});
        if (mPhaseFrames < ROUND_OVER_FRAMES)
        {
            break;
        }
        if (mPlayerWins >= getRoundsToWin())
        {
            mTally.rivalBonus = ROUND_BONUS * mPlayerWins;
            finishStage();
        }
        else if (mRivalWins >= getRoundsToWin())
        {
            setPhase(Phase::Defeated);
        }
        else
        {
            ++mRound;
            startRound();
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
        tickWorld(InputFrame{});
        if (mPhaseFrames >= DEFEAT_FRAMES)
        {
            setPhase(mContinuesLeft > 0 ? Phase::Continue : Phase::GameOver);
        }
        break;
    case Phase::Continue:
        tickWorld(InputFrame{});
        if (mPhaseFrames >= CONTINUE_FRAMES)
        {
            giveUp();
        }
        break;
    case Phase::StageClear:
        tickWorld(InputFrame{});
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
    if (mInDuel)
    {
        // The match starts over from the first round
        player.setMeter(mScreenMeter);
        beginMatch();
        return;
    }
    player.reset(screenLeft(mScreen) + kStartOffset, 1);
    player.setMeter(mScreenMeter);
    if (mBoss)
    {
        // The boss picks up from the start of the phase it was in
        mEncounter->getArena().clearEffects();
        mBoss->retryPhase();
        setPhase(Phase::BossFight);
        return;
    }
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
