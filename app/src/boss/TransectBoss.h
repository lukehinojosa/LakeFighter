#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "../combat/Arena.h"
#include "BossData.h"

enum class HandState
{
    Hover,
    SmackAim, // Shadow growing on the floor beneath
    SmackDrop,
    SmackFlat,
    GrabLower,
    GrabSweep,
    Holding, // The player is in the sample bag
    Open, // Left open after a missed or escaped grab
    Staggered,
    Rising,
    SwipeWindup, // Ruggles barks off screen at the side he will run in from; the hand rests in the water
    SwipeAcross, // Ruggles running or leaping across, at the hand's place
    SwipePause, // Ruggles digging on the far side, open to hits
    SwipeLeave, // Ruggles running off, before the hand comes back
    Withdrawn // Pulled up off screen: between phases, or the fight is over
};

enum class QuadratState
{
    None,
    Warning, // Its shadow on the sand
    Falling,
    Down, // Lying in the way
    Lifting
};

// A square sampling frame dropped onto the sand in phase 2; it blocks walking but can be jumped
struct Quadrat
{
    QuadratState state = QuadratState::None;
    int frames = 0;
    float x = 0.0f;
    float y = 0.0f;
};

// Dropped by the researcher when the fight is won
struct Clipboard
{
    bool active = false;
    bool landed = false;
    float x = 0.0f;
    float y = 0.0f;
    float fallSpeed = 0.0f;
    float angle = 0.0f;
};

struct BossHand
{
    HandState state = HandState::Hover;
    int frames = 0;
    int side = -1; // -1 for the left hand, +1 for the right
    float x = 0.0f;
    float y = 0.0f; // Height of the hand's underside above the floor
    float homeX = 0.0f;
    float targetX = 0.0f; // Where a smack will land
    int sweepDirection = 1;
    bool swipeHigh = false;
    bool impactDone = false;
    int stagger = 0;
    int sinceHit = 1000;
    int hitFlash = 0;
};

// The Transect boss: a researcher's two hands reaching into the arena. They share one health bar and each has its
// own stagger. The hands act on the stage's arena around the player, who fights them with the usual moves.
class TransectBoss
{
public:
    static constexpr float HOVER_Y = 128.0f;
    static constexpr float HAND_WIDTH = 44.0f;
    static constexpr float HAND_HEIGHT = 30.0f;
    static constexpr float FLAT_WIDTH = 52.0f;
    static constexpr float FLAT_HEIGHT = 40.0f; // The raised wrist too, so standing attacks reach a hand on the floor
    static constexpr float GRAB_HEIGHT = 28.0f; // Low enough to jump over, too tall to crouch under
    static constexpr int ESCAPE_STUN = 12;
    static constexpr float SWIPE_HIGH_Y = 44.0f; // Over a crouching player, into a standing one
    static constexpr float SWIPE_HEIGHT = 26.0f;
    static constexpr float QUADRAT_WIDTH = 44.0f;
    static constexpr float QUADRAT_HEIGHT = 14.0f;

    // The player stands in playerSlot of arena; left and right are the screen the fight is locked to
    TransectBoss(Arena& arena, int playerSlot, const BossData& data, float left, float right, unsigned seed);

    // One or two players: each hand goes after whoever is nearer, and its attacks catch anyone in the way
    TransectBoss(Arena& arena, std::vector<int> playerSlots, const BossData& data, float left, float right, unsigned seed);

    // Full health, both hands back at the top
    void start();

    // Back to the health the current phase started with, both hands back at the top
    void retryPhase();

    // 1, or 2 once health drops below the phase 2 share
    int getPhase() const { return mPhase; }
    bool isChangingPhase() const { return mTransition > 0; }

    // Frames since the current phase started or was retried
    int getPhaseTicks() const { return mPhaseTicks; }

    void tick(const InputFrame& input);

    // One input for each player, in the order their slots were given
    void tick(const std::vector<InputFrame>& inputs);

    int getHealth() const { return mHealth; }
    int getMaxHealth() const { return mData.health; }
    bool isDefeated() const { return mHealth <= 0; }
    const BossData& getData() const { return mData; }

    const BossHand& getHand(int index) const { return mHands[index]; }
    BossHand& getHand(int index) { return mHands[index]; }
    static constexpr int HAND_COUNT = 2;

    // Where each hand can be hit right now
    Rect getHurtbox(int index) const;

    // The hand holding a player in the bag, or -1, with how far they've mashed toward getting out
    int getHoldingHand() const;
    int getHeldSlot() const { return mHeldSlot; } // The player in the bag
    float getPlayerX() const;

    // Where the researcher stands, and how far out on the lake he is: 1 when the fight starts, 0 at the shore, and
    // back out to 1 once he's beaten
    float getResearcherX() const { return mResearcherX; }
    float getResearcherDistance() const;
    bool isResearcherLeaving() const; // Beaten, and wading away with his back to the beach
    bool isWadingIn() const { return mWade > 0; }
    static constexpr int LEAVE_DELAY = 45; // Frames he stands dazed before turning to go
    static constexpr int LEAVE_FRAMES = 100;
    float getEscapeProgress() const;

    // Counts hits landed on the hands, so a display can notice a new one
    int getHitEvents() const { return mHitEvents; }

    const Quadrat& getQuadrat() const { return mQuadrat; }
    const Clipboard& getClipboard() const { return mClipboard; }

    // Grabs that caught the player, and how many of those they mashed out of, over the whole fight
    int getGrabsCaught() const { return mGrabsCaught; }
    int getGrabsEscaped() const { return mGrabsEscaped; }

    // How far to shake the screen this frame
    float getShakeX() const;
    float getShakeY() const;

    // Starts an attack now, for tests and tuning
    void startSmack(int hand);
    void startGrab(int hand);
    void startDoubleGrab();
    void startSwipe(int hand, bool high);
    void dropQuadrat(float x);

    // Points the hands at another arena with the same fighters, such as the copy in a copied stage
    void rebind(Arena& arena);

    const std::vector<int>& getPlayerSlots() const { return mPlayers; }
    float getLeft() const { return mLeft; }
    float getRight() const { return mRight; }
    unsigned getSeed() const { return mSeed; }

    // For rollback snapshots: everything but the boss's data, which comes from the stage
    template<typename V>
    void visitState(V& v);

private:
    Fighter& player(); // The player the hand being worked out is after
    void retarget(float x); // To the standing player nearest this point
    bool anyStanding() const;
    float roll();
    std::uint32_t nextRandom();
    float focusX() const;
    void enter(BossHand& hand, HandState state);
    void schedule();
    void updateHand(BossHand& hand);
    void updateHolding(BossHand& hand, const InputFrame& input);
    void updateTransition();
    void updateQuadrat();
    void updateClipboard();
    void blockPlayer();
    void startPhaseTwo();
    void setHomes();
    void shake(int frames, float strength);
    bool touchesPlayer(const Rect& area) const;
    int grabWindup() const;
    float grabSpeed() const;
    void hitPlayer(BossHand& hand, const std::string& attack, int damage, int away = 0);
    void release(BossHand& hand);
    void resolvePlayerHits();
    void damageHand(BossHand& hand, const HitData& hit, const std::string& move);
    bool canTouchPlayer() const;
    float clampX(float x) const;

    Arena* mpArena; // Never null; a pointer so a copied stage can point its copy at its own arena
    std::vector<int> mPlayers;
    int mPlayerSlot; // The current target, one of mPlayers
    int mHeldSlot = -1;
    BossData mData;
    float mLeft;
    float mRight;
    unsigned mSeed;
    std::uint32_t mRandom;

    std::array<BossHand, HAND_COUNT> mHands;
    int mHealth = 0;
    int mPhaseStartHealth = 0;
    int mRest = 0;
    bool mRestRolled = false;
    int mLastHand = 1;
    int mMashCount = 0;
    int mLastDirection = 5;
    int mHitEvents = 0;
    int mTick = 0;

    int mPhase = 1;
    int mPhaseTicks = 0;
    int mTransition = 0;
    float mPhase2Centre = 0.0f; // Where the researcher stands after repositioning
    float mResearcherX = 0.0f;
    int mWade = 0;
    int mDefeatFrames = 0;
    int mGrabsCaught = 0;
    int mGrabsEscaped = 0;
    Quadrat mQuadrat;
    int mQuadratTimer = 0;
    bool mQuadratRolled = false;
    Clipboard mClipboard;
    int mShake = 0;
    float mShakeStrength = 0.0f;
};

template<typename V>
void TransectBoss::visitState(V& v)
{
    if constexpr (V::READING)
    {
        std::size_t size = 0;
        v.count(size);
        mPlayers.assign(size, 0);
    }
    else
    {
        v.count(mPlayers.size());
    }
    for (int& slot : mPlayers)
    {
        v.value(slot);
    }
    v.value(mPlayerSlot);
    v.value(mHeldSlot);
    v.value(mLeft);
    v.value(mRight);
    v.value(mSeed);
    v.value(mRandom);
    for (BossHand& hand : mHands)
    {
        v.value(hand.state);
        v.value(hand.frames);
        v.value(hand.side);
        v.value(hand.x);
        v.value(hand.y);
        v.value(hand.homeX);
        v.value(hand.targetX);
        v.value(hand.sweepDirection);
        v.value(hand.swipeHigh);
        v.value(hand.impactDone);
        v.value(hand.stagger);
        v.value(hand.sinceHit);
        v.value(hand.hitFlash);
    }
    v.value(mHealth);
    v.value(mPhaseStartHealth);
    v.value(mRest);
    v.value(mRestRolled);
    v.value(mLastHand);
    v.value(mMashCount);
    v.value(mLastDirection);
    v.value(mHitEvents);
    v.value(mTick);
    v.value(mPhase);
    v.value(mPhaseTicks);
    v.value(mTransition);
    v.value(mPhase2Centre);
    v.value(mResearcherX);
    v.value(mWade);
    v.value(mDefeatFrames);
    v.value(mGrabsCaught);
    v.value(mGrabsEscaped);
    v.value(mQuadrat.state);
    v.value(mQuadrat.frames);
    v.value(mQuadrat.x);
    v.value(mQuadrat.y);
    v.value(mQuadratTimer);
    v.value(mQuadratRolled);
    v.value(mClipboard.active);
    v.value(mClipboard.landed);
    v.value(mClipboard.x);
    v.value(mClipboard.y);
    v.value(mClipboard.fallSpeed);
    v.value(mClipboard.angle);
    v.value(mShake);
    v.value(mShakeStrength);
}
