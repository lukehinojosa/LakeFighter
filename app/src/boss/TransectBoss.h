#pragma once

#include <array>
#include <random>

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
    Withdrawn // The fight is over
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

    // The player stands in playerSlot of arena; left and right are the screen the fight is locked to
    TransectBoss(Arena& arena, int playerSlot, const BossData& data, float left, float right, unsigned seed);

    // Full health, both hands back at the top
    void start();

    // Back to the health the current phase started with, both hands back at the top
    void retryPhase();

    void tick(const InputFrame& input);

    int getHealth() const { return mHealth; }
    int getMaxHealth() const { return mData.health; }
    bool isDefeated() const { return mHealth <= 0; }
    const BossData& getData() const { return mData; }

    const BossHand& getHand(int index) const { return mHands[index]; }
    BossHand& getHand(int index) { return mHands[index]; }
    static constexpr int HAND_COUNT = 2;

    // Where each hand can be hit right now
    Rect getHurtbox(int index) const;

    // The hand holding the player in the bag, or -1, with how far they've mashed toward getting out
    int getHoldingHand() const;
    float getEscapeProgress() const;

    // Counts hits landed on the hands, so a display can notice a new one
    int getHitEvents() const { return mHitEvents; }

    // Starts an attack now, for tests and tuning
    void startSmack(int hand);
    void startGrab(int hand);

private:
    Fighter& player();
    float roll();
    float focusX() const;
    void enter(BossHand& hand, HandState state);
    void schedule();
    void updateHand(BossHand& hand);
    void updateHolding(BossHand& hand, const InputFrame& input);
    void hitPlayer(BossHand& hand, int damage);
    void release(BossHand& hand);
    void resolvePlayerHits();
    void damageHand(BossHand& hand, const HitData& hit);
    bool canTouchPlayer() const;
    float clampX(float x) const;

    Arena& mArena;
    int mPlayerSlot;
    BossData mData;
    float mLeft;
    float mRight;
    unsigned mSeed;
    std::mt19937 mRandom;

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
};
