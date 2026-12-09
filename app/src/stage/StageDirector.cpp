#include "StageDirector.h"

#include <algorithm>
#include <cmath>

namespace
{
    const float kStartOffset = 96.0f; // Where the player stands as a stage or a continued screen starts
    const float kPartnerGap = 36.0f; // The second player starts this far to the right of the first
}

StageDirector::StageDirector(const CharacterData& player, const std::vector<StageData>& stages,
                             const std::map<std::string, const CharacterData*>& enemies, unsigned seed)
    : StageDirector(std::vector<const CharacterData*>{ &player }, stages, enemies, seed)
{
}

StageDirector::StageDirector(const std::vector<const CharacterData*>& players, const std::vector<StageData>& stages,
                             const std::map<std::string, const CharacterData*>& enemies, unsigned seed)
    : mpStages(&stages), mPlayers(players), mEnemies(enemies), mSeed(seed)
{
    for (const auto& entry : mEnemies)
    {
        mCharacters.push_back(entry.second);
    }
    mEncounter = std::make_unique<Encounter>(players, EncounterSettings{}, mSeed);
    start();
}

StageDirector::StageDirector(const StageDirector& other)
    : mpStages(other.mpStages), mPlayers(other.mPlayers), mCharacters(other.mCharacters), mEnemies(other.mEnemies), mSeed(other.mSeed),
      mEncounter(other.mEncounter), mBoss(other.mBoss)
{
    copyRunFrom(other);
}

StageDirector& StageDirector::operator=(const StageDirector& other)
{
    if (this != &other)
    {
        mpStages = other.mpStages;
        mPlayers = other.mPlayers;
        mCharacters = other.mCharacters;
        mEnemies = other.mEnemies;
        mSeed = other.mSeed;
        mEncounter = other.mEncounter;
        mBoss = other.mBoss;
        copyRunFrom(other);
    }
    return *this;
}

void StageDirector::copyRunFrom(const StageDirector& other)
{
    if (mBoss != nullptr)
    {
        mBoss->rebind(mEncounter->getArena());
    }
    mPhase = other.mPhase;
    mPhaseFrames = other.mPhaseFrames;
    mStage = other.mStage;
    mScreen = other.mScreen;
    mScreenFrames = other.mScreenFrames;
    mCameraX = other.mCameraX;
    mContinuesLeft = other.mContinuesLeft;
    mScreenMeters = other.mScreenMeters;
    mScreenBanked = other.mScreenBanked;
    mStageBanked = other.mStageBanked;
    mInDuel = other.mInDuel;
    mRivalSlots = other.mRivalSlots;
    mRound = other.mRound;
    mPlayerWins = other.mPlayerWins;
    mRivalWins = other.mRivalWins;
    mRoundFrames = other.mRoundFrames;
    mRivalMeters = other.mRivalMeters;
    mRoundResult = other.mRoundResult;
    mTimeUp = other.mTimeUp;
    mRunScore = other.mRunScore;
    mRunCollected = other.mRunCollected;
    mTally = other.mTally;
}

int StageDirector::characterId(const CharacterData* pData) const
{
    if (pData == nullptr)
    {
        return -1;
    }
    for (int index = 0; index < (int)mPlayers.size(); ++index)
    {
        if (mPlayers[index] == pData)
        {
            return index;
        }
    }
    for (int index = 0; index < (int)mCharacters.size(); ++index)
    {
        if (mCharacters[index] == pData)
        {
            return (int)mPlayers.size() + index;
        }
    }
    return -1;
}

const CharacterData* StageDirector::characterAt(int id) const
{
    if (id >= 0 && id < (int)mPlayers.size())
    {
        return mPlayers[id];
    }
    id -= (int)mPlayers.size();
    return id >= 0 && id < (int)mCharacters.size() ? mCharacters[id] : nullptr;
}

void StageDirector::makeBoss(const std::vector<int>& players, float left, float right, unsigned seed)
{
    mBoss = std::make_unique<TransectBoss>(mEncounter->getArena(), players, getStage().boss, left, right, seed);
}

void StageDirector::placePlayers(float x)
{
    for (int player = 0; player < getPlayerCount(); ++player)
    {
        mEncounter->getArena().getFighter(player).reset(x + kPartnerGap * (float)player, 1);
    }
}

void StageDirector::start(int firstStage)
{
    mRunScore = 0;
    mRunCollected = 0;
    mContinuesLeft = CONTINUES;
    mEncounter->reset();
    if (mpStages->empty())
    {
        setPhase(Phase::Complete);
        return;
    }
    enterStage(std::clamp(firstStage, 0, (int)mpStages->size() - 1), false);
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
    std::vector<int> health;
    std::vector<int> meters;
    for (int player = 0; player < getPlayerCount(); ++player)
    {
        const Fighter& fighter = mEncounter->getArena().getFighter(player);
        health.push_back(fighter.isDefeated() ? (int)std::lround(fighter.getMaxHealth() * REVIVE_HEALTH) : fighter.getHealth());
        meters.push_back(fighter.getMeter());
    }
    mStage = stage;
    mStageBanked = false;
    mInDuel = false;
    mTally = StageTally{};
    placePlayers(screenLeft(0) + kStartOffset);
    if (heal)
    {
        for (int player = 0; player < getPlayerCount(); ++player)
        {
            Fighter& fighter = mEncounter->getArena().getFighter(player);
            int gift = (int)std::lround(fighter.getMaxHealth() * getStage().heal);
            fighter.setHealth(std::min(fighter.getMaxHealth(), health[player] + gift));
            fighter.setMeter(meters[player]);
        }
    }
    beginScreen(0);
    mBoss.reset();
    mEncounter->getArena().clearFocus();
    if (getStage().hasBoss)
    {
        EncounterSettings settings = screenSettings(0);
        std::vector<int> players;
        for (int player = 0; player < getPlayerCount(); ++player)
        {
            players.push_back(player);
        }
        makeBoss(players, settings.left, settings.right, mSeed + (unsigned)stage);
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
    mScreenMeters.clear();
    for (int player = 0; player < getPlayerCount(); ++player)
    {
        mScreenMeters.push_back(mEncounter->getArena().getFighter(player).getMeter());
    }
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
    mTally.healthBonus = 0;
    for (int player = 0; player < getPlayerCount(); ++player)
    {
        if (!mEncounter->isPlayerDown(player))
        {
            mTally.healthBonus += mEncounter->getArena().getFighter(player).getHealth();
        }
    }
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
    mRivalMeters.assign(getPlayerCount(), 0);
    mScreenMeters.clear();
    for (int player = 0; player < getPlayerCount(); ++player)
    {
        mScreenMeters.push_back(mEncounter->getArena().getFighter(player).getMeter());
    }
    startRound();
}

void StageDirector::startRound()
{
    // Everyone starts each round at full health; meter carries over
    for (int player = 0; player < getPlayerCount(); ++player)
    {
        Fighter& fighter = mEncounter->getArena().getFighter(player);
        int meter = fighter.getMeter();
        fighter.reset(fighter.getX(), 1);
        fighter.setMeter(meter);
    }
    EncounterSettings settings = screenSettings(mScreen);
    settings.tier = getStage().finale.tier;
    std::vector<const CharacterData*> rivals(getPlayerCount(), findRival());
    mRivalSlots = mEncounter->startDuel(settings, rivals);
    for (int index = 0; index < (int)mRivalSlots.size(); ++index)
    {
        mEncounter->getArena().getFighter(mRivalSlots[index]).setMeter(index < (int)mRivalMeters.size() ? mRivalMeters[index] : 0);
    }
    mRoundFrames = 0;
    mRoundResult = RoundResult::None;
    mTimeUp = false;
    setPhase(Phase::RoundIntro);
}

void StageDirector::endRound()
{
    const Arena& arena = mEncounter->getArena();
    bool playerDown = mEncounter->isPlayerDefeated();
    bool rivalDown = true;
    float playerShare = 0.0f;
    float rivalShare = 0.0f;
    for (int player = 0; player < getPlayerCount(); ++player)
    {
        const Fighter& fighter = arena.getFighter(player);
        playerShare += fighter.isDefeated() ? 0.0f : (float)fighter.getHealth() / (float)fighter.getMaxHealth();
    }
    for (int slot : mRivalSlots)
    {
        const Fighter& rival = arena.getFighter(slot);
        rivalDown = rivalDown && rival.isDefeated();
        rivalShare += rival.isDefeated() ? 0.0f : (float)rival.getHealth() / (float)rival.getMaxHealth();
    }
    mTimeUp = !playerDown && !rivalDown && mRoundFrames >= getStage().finale.roundSeconds * 60;
    if (!playerDown && !rivalDown && !mTimeUp)
    {
        return;
    }
    if (mTimeUp)
    {
        // Whichever side has more of its health left takes it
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
    mRivalMeters.clear();
    for (int slot : mRivalSlots)
    {
        mRivalMeters.push_back(arena.getFighter(slot).getMeter());
    }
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

void StageDirector::tickWorld(const std::vector<InputFrame>& inputs)
{
    if (mBoss)
    {
        mBoss->tick(inputs);
    }
    else
    {
        mEncounter->tick(inputs);
    }
}

void StageDirector::tick(const InputFrame& input)
{
    tick(std::vector<InputFrame>{ input });
}

void StageDirector::tick(const std::vector<InputFrame>& input)
{
    const std::vector<InputFrame> idle;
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
        mBoss->tick(idle);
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
            mEncounter->revivePlayers(REVIVE_HEALTH);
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
        mEncounter->tick(idle);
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
        for (int player = 1; player < getPlayerCount(); ++player)
        {
            playerX = std::max(playerX, mEncounter->getArena().getFighter(player).getX()); // Whoever is out in front
        }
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
        tickWorld(idle);
        if (mPhaseFrames >= DEFEAT_FRAMES)
        {
            setPhase(mContinuesLeft > 0 ? Phase::Continue : Phase::GameOver);
        }
        break;
    case Phase::Continue:
        tickWorld(idle);
        if (mPhaseFrames >= CONTINUE_FRAMES)
        {
            giveUp();
        }
        break;
    case Phase::StageClear:
        tickWorld(idle);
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
    auto restoreMeters = [this]() {
        for (int player = 0; player < getPlayerCount() && player < (int)mScreenMeters.size(); ++player)
        {
            mEncounter->getArena().getFighter(player).setMeter(mScreenMeters[player]);
        }
    };
    if (mInDuel)
    {
        // The match starts over from the first round
        restoreMeters();
        beginMatch();
        return;
    }
    placePlayers(screenLeft(mScreen) + kStartOffset);
    restoreMeters();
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
    if (mStage + 1 < (int)mpStages->size())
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
