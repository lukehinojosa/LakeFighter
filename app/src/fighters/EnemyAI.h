#pragma once

#include <deque>
#include <string>

#include "../combat/StateVisit.h"
#include "../input/InputTypes.h"

class Arena;
class Fighter;
struct MoveData;

// Adds the inputs that start a move to a script, such as a quarter circle then the button, for a fighter facing its way
void scriptMove(const Fighter& me, const std::string& moveName, std::deque<InputFrame>& script);

// How sharp an enemy is; stages pick a tier, and harder tiers react faster and guard more
struct AiTier
{
    int reaction = 20; // Frames before it notices what its target is doing
    float blockChance = 0.25f; // Chance to guard each attack it sees coming
    float antiAirChance = 0.15f; // Chance to swat a jump-in out of the air
    float aggression = 0.4f; // Chance to attack each time it decides, when in range and allowed to
    int decisionFrames = 24; // How long it sticks with a plan before rethinking
    float punishChance = 0.0f; // Chance to punish a move it sees left open, for enemies with a punish move
};

// Drives an enemy fighter by producing its input each step, the same way a controller drives the player. What it
// attacks with and where it stands come from the ai section of its character file; how sharp it is comes from
// the tier. It guards some attacks, sometimes guards ahead of them up close, swats some jump-ins, and hangs back when
// another enemy has the turn.
class EnemyAI
{
public:
    EnemyAI(AiTier tier, unsigned seed);

    // mayAttack: whether this enemy has the turn to press in; others keep their distance
    InputFrame think(const Arena& arena, int self, bool mayAttack);

    const AiTier& getTier() const { return mTier; }

    // For rollback snapshots; targetData is the character whose moves it may have judged, the players'
    template<typename V>
    void visitState(V& v, const CharacterData& targetData);

private:
    enum class Plan
    {
        Approach,
        Hold,
        Retreat,
        Guard // Up close, guarding before any attack comes, low or high, so fast moves can't always get through
    };

    struct Seen
    {
        float x = 0.0f;
        bool airborne = false;
        bool attacking = false;
        bool crouching = false;
    };

    void choosePlan(const Fighter& me, float distance, bool mayAttack);
    void queueMove(const Fighter& me, const std::string& moveName); // Queues the inputs that start the move
    void queueHop(const Fighter& me, bool forward);
    void queueDash(const Fighter& me);
    bool canUse(const Fighter& me, const std::string& moveName) const; // Enough meter, and no projectile already out
    float roll(); // From 0 to 1

    AiTier mTier;
    unsigned mRng;
    std::deque<Seen> mSeen;
    std::deque<InputFrame> mScript; // Inputs still to send for a move or hop under way
    Plan mPlan = Plan::Approach;
    int mPlanFrames = 0;
    bool mSawAttack = false;
    bool mGuarding = false;
    bool mGuardLow = false;
    bool mSawJump = false;
    bool mAntiAir = false;
    const MoveData* mLastPunished = nullptr; // So each opening is judged once
    bool mHadTurn = false;
    bool mFirstThought = true;
};

namespace state
{
    // A deque's length, then each item through visit
    template<typename V, typename T, typename F>
    void visitDeque(V& v, std::deque<T>& items, F visit)
    {
        if constexpr (V::READING)
        {
            std::size_t size = 0;
            v.count(size);
            items.assign(size, T{});
        }
        else
        {
            v.count(items.size());
        }
        for (T& item : items)
        {
            visit(item);
        }
    }
}

template<typename V>
void EnemyAI::visitState(V& v, const CharacterData& targetData)
{
    v.value(mTier);
    v.value(mRng);
    state::visitDeque(v, mSeen, [&v](Seen& seen) {
        v.value(seen.x);
        v.value(seen.airborne);
        v.value(seen.attacking);
        v.value(seen.crouching);
    });
    state::visitDeque(v, mScript, [&v](InputFrame& input) { state::visitInput(v, input); });
    v.value(mPlan);
    v.value(mPlanFrames);
    v.value(mSawAttack);
    v.value(mGuarding);
    v.value(mGuardLow);
    v.value(mSawJump);
    v.value(mAntiAir);
    v.move(mLastPunished, targetData);
    v.value(mHadTurn);
    v.value(mFirstThought);
}
