#pragma once

#include <array>
#include <cstdint>
#include <vector>

#include "../combat/MoveData.h"
#include "../combat/StateVisit.h"
#include "../input/InputBuffer.h"
#include "../input/InputTypes.h"

enum class FighterState
{
    Idle,
    Walk,
    Crouch,
    PreJump,
    Air,
    Landing,
    Dash,
    Attack,
    Hitstun,
    Blockstun,
    AirHit,
    Knockdown,
    GetUp,
    Grabbing, // Holding the opponent at the start of a throw
    Grabbed, // Held by a throw, with a moment to break free
    Dazed, // Beaten and lying still until collected or reattached
    KO // Beaten for good
};

const char* stateName(FighterState state);

enum class Stance
{
    Standing,
    Crouching,
    Airborne
};

// What a fighter knows about its opponent when deciding what to do this step
struct OpponentView
{
    float x = 0.0f;
    bool threatening = false; // An attack or projectile is coming, so holding back guards instead of walking away
};

// What the arena should do on behalf of a fighter after its step
struct FighterRequests
{
    const MoveData* pProjectile = nullptr; // Throw this move's projectile
    int superFreeze = 0; // Stop everything for this many frames
};

// One fighter's movement, attacks and reactions, advanced one 60 Hz step at a time. Positions are in world units
// with the floor at y = 0; facing is +1 for right and -1 for left.
class Fighter
{
public:
    static constexpr int ATTACK_BUFFER_FRAMES = 4;
    static constexpr int DASH_WINDOW_FRAMES = 12;
    static constexpr int METER_MAX = 1000;
    static constexpr int EARLY_PRESS_FRAMES = 6; // A motion may finish this long after its button
    static constexpr int THROW_PRESS_FRAMES = 2; // LS and LF count as a throw when pressed this close together
    static constexpr int ARMOR_FLASH_FRAMES = 12;

    Fighter(const CharacterData& data, float x, int facing);

    // Back to full health and standing, for a round start or after the frame data is reloaded
    void reset(float x, int facing);

    void update(const InputFrame& input, const OpponentView& opponent);

    // While hitstop freezes the action: keeps attack presses so a cancel can be input during the freeze
    void bufferDuringHitstop(const InputFrame& input);

    // Called by the arena when this fighter's attack touches the opponent
    void onAttackConnected(const HitData& hit, bool blocked);
    void receiveHit(const HitData& hit, MoveKind kind, int attackerFacing, bool blocked);

    // Meter for the thrower when their projectile hits
    void onProjectileConnected(const HitData& hit, bool blocked);

    // Throws: the arena grabs, then either finishes the throw or breaks it when the defender presses throw in time
    bool isThrowable() const;
    void startGrabbing();
    void becomeGrabbed();
    bool takeThrowTech(); // True once if the throw was pressed recently enough to break a grab
    bool isBackThrow() const { return mBackThrow; }
    void breakThrow(int pushDirection);
    void finishThrow();

    // Collected and cleared by the arena after each step
    FighterRequests takeRequests();
    void setProjectileActive(bool active) { mProjectileActive = active; }
    bool isProjectileActive() const { return mProjectileActive; }

    // Counts down after armor soaks a hit, for drawing the flash
    int getArmorFlash() const { return mArmorFlash; }

    // How hard the current move pulls the opponent in, with the range it reaches
    const MovePull* getActivePull() const;

    // Whether this fighter, as it stands after this step's input, would block a move with this guard
    bool canBlock(Guard guard) const;

    std::vector<Rect> getHitboxes() const;
    std::vector<Rect> getHurtboxes() const;
    Rect getPushbox() const;

    float getX() const { return mX; }
    float getY() const { return mY; }
    float getVelX() const { return mVelX; }
    float getVelY() const { return mVelY; }
    void setX(float x) { mX = x; }
    int getFacing() const { return mFacing; }
    FighterState getState() const { return mState; }
    int getStateFrame() const { return mStateFrame; }
    Stance getStance() const;
    bool isAirborne() const { return getStance() == Stance::Airborne; }
    bool isInvulnerable() const;
    bool isLowInvulnerable() const;

    // True when this step reached a point where the fighter was free to act, even if it then started something
    bool wasActionableThisStep() const { return mActionableThisStep; }

    // An attack in startup or active frames, which an opponent holding back should guard against
    bool isThreatening() const;
    bool isGuarding() const { return mGuardPose || mState == FighterState::Blockstun; }

    // How far the fighter slid from pushback this step, so the arena can pass it on at a wall
    float getLastSlide() const { return mLastSlide; }

    const MoveData* getCurrentMove() const { return mState == FighterState::Attack ? mMove : nullptr; }
    const MoveData* getGrabMove() const { return mGrabMove; } // The throw holding someone now, if any

    // Counts every move started, with the latest one, so a watcher can see each new move
    int getMovesStarted() const { return mMovesStarted; }
    const MoveData* getLastMove() const { return mMove; }
    int getMoveFrame() const { return mStateFrame; }

    // The hitboxes active right now with the group each belongs to
    std::vector<const TimedBox*> getActiveHitboxes() const;

    int getMeter() const { return mMeter; }
    void setMeter(int meter);
    void addMeter(int amount) { setMeter(mMeter + amount); }

    // Moves with an input, super first, for the training command list
    const std::vector<const MoveData*>& getCommandMoves() const { return mCommands; }

    // Out of health, whether still falling, dazed or knocked out: no longer a target or an obstacle
    bool isDefeated() const { return mHealth <= 0; }

    // A dazed fighter gets back up with this much health
    void reattach(int health);

    int getHealth() const { return mHealth; }
    void setHealth(int health) { mHealth = health; }
    int getMaxHealth() const { return mData.health; }
    int getComboHits() const { return mComboHits; }
    int getComboDamage() const { return mComboDamage; }
    const CharacterData& getData() const { return mData; }

    // Every field that changes as the fighter plays, for rollback checksums and snapshots
    template<typename V>
    void visitState(V& v);
    std::uint32_t checksum() const;

private:
    void enter(FighterState state);
    void returnToNeutral();
    void faceToward(float x);
    int relativeDirection() const;

    // Which kinds of command move can start from where the fighter is
    enum class CancelLevel
    {
        Neutral,
        FromNormal,
        FromSpecial
    };

    void readInput(const InputFrame& input);
    void recordInput(const InputFrame& input); // Into the facing-relative history, reading commands and throws
    void storeAttackPress(ButtonMask pressed);
    bool findCommands(ButtonMask buttons, int latestAgo); // Fills the pending commands; false when none match
    bool takeBufferedAttack(Button& button);
    const MoveData* takeCommand(CancelLevel level);
    bool takeThrow();

    void actOnGround(const OpponentView& opponent);
    void startNormal(Stance stance, Button button);
    void startMove(const MoveData* pMove, Stance stance);
    void startThrow();
    void applyMoveFrame();
    void updateAttack(const OpponentView& opponent);
    void updateDash();
    int dashFrames() const;
    bool stepAirborne(); // Returns true on the step that lands
    void applySlide();

    const CharacterData& mData;
    std::array<std::array<const MoveData*, 6>, 3> mNormals{}; // [stance][button]
    std::vector<const MoveData*> mCommands;
    const MoveData* mThrowMove = nullptr;
    const MoveData* mGrabMove = nullptr; // The throw or command grab holding someone now

    float mX = 0.0f;
    float mY = 0.0f;
    float mVelX = 0.0f;
    float mVelY = 0.0f;
    int mFacing = 1;
    FighterState mState = FighterState::Idle;
    int mStateFrame = 1;
    int mHealth = 0;

    InputFrame mInput;
    int mTick = 0;
    int mPrevRelative = 5;
    int mLastForwardTap = -100;
    int mLastBackTap = -100;
    int mDashRequest = 0; // +1 forward, -1 back, 0 none
    int mDashRequestFrames = 0;
    Button mBufferedAttack = Button::LS;
    int mBufferFrames = 0;
    InputBuffer mHistory; // Directions relative to facing, for reading motions
    std::vector<const MoveData*> mPendingCommands; // Commands found on the last press, best first
    int mCommandFrames = 0;
    ButtonMask mEarlyButtons = 0; // Pressed without a command yet, in case the motion finishes just after
    int mEarlyAgo = 0;
    int mThrowFrames = 0;
    bool mBackThrow = false;

    const MoveData* mMove = nullptr;
    int mMovesStarted = 0;
    bool mMoveConnected = false;
    unsigned int mGroupsDone = 0; // Hit groups of the current move that have already connected
    bool mLaunched = false; // The current move has left the ground
    int mLandingFrames = 3;
    bool mCrouching = false;
    bool mAirAttackUsed = false;
    bool mAttackInAir = false;
    int mDashDir = 1;
    int mStun = 0;
    float mPushRemaining = 0.0f;
    float mLastSlide = 0.0f;
    bool mGuardPose = false;
    bool mActionableThisStep = false;
    int mComboHits = 0;
    int mComboDamage = 0;

    int mMeter = 0;
    bool mProjectileActive = false;
    bool mArmorUsed = false; // This move's armor has taken its hit
    int mArmorFlash = 0;
    FighterRequests mRequests;
};

template<typename V>
void Fighter::visitState(V& v)
{
    v.value(mX);
    v.value(mY);
    v.value(mVelX);
    v.value(mVelY);
    v.value(mFacing);
    v.value(mState);
    v.value(mStateFrame);
    v.value(mHealth);
    state::visitInput(v, mInput);
    v.value(mTick);
    v.value(mPrevRelative);
    v.value(mLastForwardTap);
    v.value(mLastBackTap);
    v.value(mDashRequest);
    v.value(mDashRequestFrames);
    v.value(mBufferedAttack);
    v.value(mBufferFrames);
    mHistory.visitState(v);
    state::visitMoves(v, mPendingCommands, mData);
    v.value(mCommandFrames);
    v.value(mEarlyButtons);
    v.value(mEarlyAgo);
    v.value(mThrowFrames);
    v.value(mBackThrow);
    v.move(mGrabMove, mData);
    v.move(mMove, mData);
    v.value(mMovesStarted);
    v.value(mMoveConnected);
    v.value(mGroupsDone);
    v.value(mLaunched);
    v.value(mLandingFrames);
    v.value(mCrouching);
    v.value(mAirAttackUsed);
    v.value(mAttackInAir);
    v.value(mDashDir);
    v.value(mStun);
    v.value(mPushRemaining);
    v.value(mLastSlide);
    v.value(mGuardPose);
    v.value(mActionableThisStep);
    v.value(mComboHits);
    v.value(mComboDamage);
    v.value(mMeter);
    v.value(mProjectileActive);
    v.value(mArmorUsed);
    v.value(mArmorFlash);
    v.move(mRequests.pProjectile, mData);
    v.value(mRequests.superFreeze);
}
