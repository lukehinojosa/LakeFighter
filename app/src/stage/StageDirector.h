#pragma once

#include <map>
#include <memory>
#include <string>
#include <vector>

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
};

// Runs an arcade run through the stages: locks each screen until its wave is collected, lets the player walk the
// camera on to the next one, carries health between screens, and offers continues after a knockout
class StageDirector
{
public:
    enum class Phase
    {
        Intro, // The stage's title card
        Fighting,
        Moving, // Screen cleared: the player walks right to push the camera on to the next one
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

    // enemies maps each name a screen or juvenile lists to its data; the player, stages and enemies must outlive the director
    StageDirector(const CharacterData& player, const std::vector<StageData>& stages, const std::map<std::string, const CharacterData*>& enemies,
                  unsigned seed = 1);

    // A new run from the first stage
    void start();

    void tick(const InputFrame& input);

    // Only during Continue: the current screen starts over at full health, or the run ends
    void continueRun();
    void giveUp();

    // Leaves the stage clear early once the tally has shown
    void advance();

    Phase getPhase() const { return mPhase; }
    int getPhaseFrames() const { return mPhaseFrames; }
    Encounter& getEncounter() { return *mEncounter; }
    const Encounter& getEncounter() const { return *mEncounter; }
    const StageData& getStage() const { return mStages[mStage]; }
    const ScreenData& getScreen() const { return getStage().screens[mScreen]; }
    int getStageIndex() const { return mStage; }
    int getScreenIndex() const { return mScreen; }
    int getStageCount() const { return (int)mStages.size(); }
    float getCameraX() const { return mCameraX; }
    int getScore() const;
    int getTotalCollected() const;
    int getContinuesLeft() const { return mContinuesLeft; }
    int getContinueSeconds() const;
    int getScreenFrames() const { return mScreenFrames; } // Frames of fighting since the screen started, for hints
    const StageTally& getTally() const { return mTally; }

private:
    float screenLeft(int screen) const;
    EncounterSettings screenSettings(int screen) const;
    void enterStage(int stage, bool heal);
    void beginScreen(int screen);
    void bankScreen();
    void finishStage();
    void setPhase(Phase phase);

    const CharacterData& mPlayer;
    const std::vector<StageData>& mStages;
    std::map<std::string, const CharacterData*> mEnemies;
    unsigned mSeed;
    std::unique_ptr<Encounter> mEncounter;

    Phase mPhase = Phase::Intro;
    int mPhaseFrames = 0;
    int mStage = 0;
    int mScreen = 0;
    int mScreenFrames = 0;
    float mCameraX = 0.0f;
    int mContinuesLeft = CONTINUES;
    int mScreenMeter = 0; // The player's meter as the screen started, restored on a continue
    bool mScreenBanked = false;
    bool mStageBanked = false;

    int mRunScore = 0; // Banked from finished stages, with their bonuses
    int mRunCollected = 0;
    StageTally mTally; // The current stage so far
};
