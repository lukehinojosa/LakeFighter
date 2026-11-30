#pragma once

#include <array>
#include <vector>

#include "../combat/MoveData.h"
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
    GetUp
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
    bool threatening = false; // An attack is coming, so holding back guards instead of walking away
};

// One fighter's movement, attacks and reactions, advanced one 60 Hz step at a time. Positions are in world units
// with the floor at y = 0; facing is +1 for right and -1 for left.
class Fighter
{
public:
    static constexpr int ATTACK_BUFFER_FRAMES = 4;
    static constexpr int DASH_WINDOW_FRAMES = 12;

    Fighter(const CharacterData& data, float x, int facing);

    // Back to full health and standing, for a round start or after the frame data is reloaded
    void reset(float x, int facing);

    void update(const InputFrame& input, const OpponentView& opponent);

    // While hitstop freezes the action: keeps attack presses so a cancel can be input during the freeze
    void bufferDuringHitstop(const InputFrame& input);

    // Called by the arena when this fighter's attack touches the opponent
    void onAttackConnected();
    void receiveHit(const MoveData& move, int attackerFacing, bool blocked);

    // Whether this fighter, as it stands after this step's input, would block a move with this guard
    bool canBlock(Guard guard) const;

    std::vector<Rect> getHitboxes() const;
    std::vector<Rect> getHurtboxes() const;
    Rect getPushbox() const;

    float getX() const { return mX; }
    float getY() const { return mY; }
    void setX(float x) { mX = x; }
    int getFacing() const { return mFacing; }
    FighterState getState() const { return mState; }
    int getStateFrame() const { return mStateFrame; }
    Stance getStance() const;
    bool isAirborne() const { return getStance() == Stance::Airborne; }
    bool isInvulnerable() const;

    // True when this step reached a point where the fighter was free to act, even if it then started something
    bool wasActionableThisStep() const { return mActionableThisStep; }

    // An attack in startup or active frames, which an opponent holding back should guard against
    bool isThreatening() const;
    bool isGuarding() const { return mGuardPose || mState == FighterState::Blockstun; }

    // How far the fighter slid from pushback this step, so the arena can pass it on at a wall
    float getLastSlide() const { return mLastSlide; }

    const MoveData* getCurrentMove() const { return mState == FighterState::Attack ? mMove : nullptr; }
    int getMoveFrame() const { return mStateFrame; }

    int getHealth() const { return mHealth; }
    void setHealth(int health) { mHealth = health; }
    int getMaxHealth() const { return mData.health; }
    int getComboHits() const { return mComboHits; }
    int getComboDamage() const { return mComboDamage; }
    const CharacterData& getData() const { return mData; }

private:
    void enter(FighterState state);
    void returnToNeutral();
    void faceToward(float x);
    int relativeDirection() const;

    void readInput(const InputFrame& input);
    void storeAttackPress(ButtonMask pressed);
    bool takeBufferedAttack(Button& button);

    void actOnGround(const OpponentView& opponent);
    void startNormal(Stance stance, Button button);
    void updateAttack(const OpponentView& opponent);
    void updateDash();
    int dashFrames() const;
    bool stepAirborne(); // Returns true on the step that lands
    void applySlide();

    const CharacterData& mData;
    std::array<std::array<const MoveData*, 6>, 3> mNormals{}; // [stance][button]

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

    const MoveData* mMove = nullptr;
    bool mMoveConnected = false;
    bool mMoveHitDone = false;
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
};
