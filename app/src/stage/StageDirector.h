#pragma once

#include <map>
#include <memory>
#include <string>
#include <vector>

#include "../boss/TransectBoss.h"
#include "../combat/CopyPtr.h"
#include "../combat/StateVisit.h"
#include "Encounter.h"
#include "StageData.h"

// What a finished stage earned, shown on the stage clear screen
struct StageTally
{
    int collected = 0;
    int reattached = 0;
    int stageScore = 0;
    int healthBonus = 0;
    int cleanBonus = 0; // For a stage where nothing reattached
    int rivalBonus = 0; // For each round won in the finale
    int bossBonus = 0; // For beating the Transect
};

// Runs an arcade run through the stages: locks each screen until its wave is collected, lets the player walk the
// camera on to the next one, carries health between screens, and offers continues after a knockout. A stage with
// a finale ends in a 1v1 against its rival, fought in rounds. With two players, each faces a rival in the finale,
// and one knocked out sits out until the screen is cleared; continues come only once both are down.
class StageDirector
{
public:
    enum class Phase
    {
        Intro, // The stage's title card
        Fighting,
        Moving, // Screen cleared: the player walks right to push the camera on to the next one
        RoundIntro, // The finale: the round's number, then the fight
        Dueling,
        BossFight,
        BossDown, // The hands withdraw before the tally
        RoundOver, // Showing who took the round
        Defeated, // Knocked out, before the continue offer
        Continue, // Counting down; continueRun or giveUp
        StageClear, // The tally; advance moves on
        GameOver,
        Complete // Every stage cleared
    };

    static constexpr float SCREEN_WIDTH = 384.0f;
    static constexpr int CONTINUES = 3;
    static constexpr int INTRO_FRAMES = 120;
    static constexpr int DEFEAT_FRAMES = 90;
    static constexpr int CONTINUE_FRAMES = 600;
    static constexpr int TALLY_FRAMES = 60; // Before the stage clear can be skipped
    static constexpr int STAGE_CLEAR_FRAMES = 420; // Moves on by itself after this
    static constexpr int CLEAN_BONUS = 500;
    static constexpr int ROUND_INTRO_FRAMES = 120;
    static constexpr int RIVAL_INTRO_FRAMES = 210; // The first round also introduces the rival
    static constexpr int ROUND_OVER_FRAMES = 150;
    static constexpr int ROUND_BONUS = 1000;
    static constexpr int BOSS_DOWN_FRAMES = 150;
    static constexpr int BOSS_BONUS = 5000;
    static constexpr float REVIVE_HEALTH = 0.5f; // Of full health, for a player back up after sitting out a screen

    enum class RoundResult
    {
        None,
        PlayerWon,
        RivalWon,
        Draw
    };

    // enemies maps each name a screen or juvenile lists to its data; the player, stages and enemies must outlive the director
    StageDirector(const CharacterData& player, const std::vector<StageData>& stages, const std::map<std::string, const CharacterData*>& enemies,
                  unsigned seed = 1);

    // One or two players, in slot order
    StageDirector(const std::vector<const CharacterData*>& players, const std::vector<StageData>& stages,
                  const std::map<std::string, const CharacterData*>& enemies, unsigned seed = 1);

    // Copies the whole run, so it can be saved and restored for rollback; the data stays shared
    StageDirector(const StageDirector& other);
    StageDirector& operator=(const StageDirector& other);

    // For rollback: everything the next step depends on, read back into a director made from the same data
    template<typename V>
    void visitState(V& v);

    // A new run, from the first stage unless one further on is given
    void start(int firstStage = 0);

    void tick(const InputFrame& input);

    // One input for each player, in slot order
    void tick(const std::vector<InputFrame>& inputs);

    // Only during Continue: the current screen starts over at full health, or the run ends
    void continueRun();
    void giveUp();

    // Leaves the stage clear early once the tally has shown
    void advance();

    Phase getPhase() const { return mPhase; }
    int getPhaseFrames() const { return mPhaseFrames; }
    Encounter& getEncounter() { return *mEncounter; }
    const Encounter& getEncounter() const { return *mEncounter; }
    const StageData& getStage() const { return (*mpStages)[mStage]; }
    const ScreenData& getScreen() const { return getStage().screens[mScreen]; }
    int getStageIndex() const { return mStage; }
    int getScreenIndex() const { return mScreen; }
    int getStageCount() const { return (int)mpStages->size(); }
    float getCameraX() const { return mCameraX; }
    int getScore() const;
    int getTotalCollected() const;
    int getContinuesLeft() const { return mContinuesLeft; }
    int getContinueSeconds() const;
    int getScreenFrames() const { return mScreenFrames; } // Frames of fighting since the screen started, for hints
    const StageTally& getTally() const { return mTally; }

    bool isInDuel() const { return mInDuel; } // In the finale
    int getRivalSlot() const { return mRivalSlots.empty() ? -1 : mRivalSlots.front(); }
    const std::vector<int>& getRivalSlots() const { return mRivalSlots; } // One for each player
    int getPlayerCount() const { return mEncounter->getPlayerCount(); }
    int getRound() const { return mRound; }
    int getPlayerWins() const { return mPlayerWins; }
    int getRivalWins() const { return mRivalWins; }
    int getRoundsToWin() const { return getStage().finale.roundsToWin; }
    int getRoundSecondsLeft() const;
    RoundResult getRoundResult() const { return mRoundResult; }
    bool wasTimeUp() const { return mTimeUp; }
    int getRoundIntroFrames() const { return mRound == 1 ? RIVAL_INTRO_FRAMES : ROUND_INTRO_FRAMES; }

    bool isBossStage() const { return mBoss != nullptr; }
    TransectBoss& getBoss() { return *mBoss; }
    const TransectBoss& getBoss() const { return *mBoss; }

private:
    float screenLeft(int screen) const;
    EncounterSettings screenSettings(int screen) const;
    void enterStage(int stage, bool heal);
    void beginScreen(int screen);
    void bankScreen();
    void finishStage();
    const CharacterData* findRival() const;
    void beginMatch();
    void startRound();
    void endRound();
    void setPhase(Phase phase);
    void tickWorld(const std::vector<InputFrame>& inputs); // The screen's enemies, or the boss
    void placePlayers(float x); // Side by side from here, facing right, at full health
    void copyRunFrom(const StageDirector& other);
    void makeBoss(const std::vector<int>& players, float left, float right, unsigned seed);
    int characterId(const CharacterData* pData) const; // The players first, then the enemies by name; -1 for none
    const CharacterData* characterAt(int id) const;


    const std::vector<StageData>* mpStages;
    std::vector<const CharacterData*> mPlayers;
    std::vector<const CharacterData*> mCharacters; // The enemies, in name order
    std::map<std::string, const CharacterData*> mEnemies;
    unsigned mSeed;
    CopyPtr<Encounter> mEncounter;
    CopyPtr<TransectBoss> mBoss; // Only on a boss stage; acts on the encounter's arena

    Phase mPhase = Phase::Intro;
    int mPhaseFrames = 0;
    int mStage = 0;
    int mScreen = 0;
    int mScreenFrames = 0;
    float mCameraX = 0.0f;
    int mContinuesLeft = CONTINUES;
    std::vector<int> mScreenMeters; // Each player's meter as the screen started, restored on a continue
    bool mScreenBanked = false;
    bool mStageBanked = false;

    bool mInDuel = false;
    std::vector<int> mRivalSlots;
    int mRound = 0;
    int mPlayerWins = 0;
    int mRivalWins = 0;
    int mRoundFrames = 0;
    std::vector<int> mRivalMeters;
    RoundResult mRoundResult = RoundResult::None;
    bool mTimeUp = false;

    int mRunScore = 0; // Banked from finished stages, with their bonuses
    int mRunCollected = 0;
    StageTally mTally; // The current stage so far
};

template<typename V>
void StageDirector::visitState(V& v)
{
    v.value(mPhase);
    v.value(mPhaseFrames);
    v.value(mStage);
    v.value(mScreen);
    v.value(mScreenFrames);
    v.value(mCameraX);
    v.value(mContinuesLeft);
    auto visitInts = [&v](std::vector<int>& values) {
        std::size_t size = values.size();
        v.count(size);
        if constexpr (V::READING)
        {
            values.assign(size, 0);
        }
        for (int& value : values)
        {
            v.value(value);
        }
    };
    visitInts(mScreenMeters);
    v.value(mScreenBanked);
    v.value(mStageBanked);
    v.value(mInDuel);
    visitInts(mRivalSlots);
    v.value(mRound);
    v.value(mPlayerWins);
    v.value(mRivalWins);
    v.value(mRoundFrames);
    visitInts(mRivalMeters);
    v.value(mRoundResult);
    v.value(mTimeUp);
    v.value(mRunScore);
    v.value(mRunCollected);
    v.value(mTally.collected);
    v.value(mTally.reattached);
    v.value(mTally.stageScore);
    v.value(mTally.healthBonus);
    v.value(mTally.cleanBonus);
    v.value(mTally.rivalBonus);
    v.value(mTally.bossBonus);
    if constexpr (V::READING)
    {
        mStage = std::clamp(mStage, 0, std::max(0, (int)mpStages->size() - 1));
    }

    mEncounter->visitState(v, [this](const CharacterData* pData) { return characterId(pData); },
                           [this](int id) { return characterAt(id); });
    bool boss = mBoss != nullptr;
    v.value(boss);
    if constexpr (V::READING)
    {
        if (!boss)
        {
            mBoss.reset();
        }
        else if (mBoss == nullptr)
        {
            makeBoss({ Encounter::PLAYER }, 0.0f, StageDirector::SCREEN_WIDTH, 1u);
        }
    }
    if (boss)
    {
        mBoss->visitState(v);
    }
}
