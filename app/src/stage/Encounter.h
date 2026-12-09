#pragma once

#include <memory>
#include <vector>

#include "../combat/Arena.h"
#include "../combat/CopyPtr.h"
#include "../fighters/EnemyAI.h"

struct EncounterSettings
{
    float left = 576.0f; // The locked screen, in world x
    float right = 960.0f;
    int quota = 6; // Enemies to collect to clear it
    std::vector<const CharacterData*> enemies; // Spawned in this order, starting over if the quota is longer
    int maxOnScreen = 2; // Dazed bodies count, so leaving them lying holds up the next enemy
    int attackers = 1; // How many enemies press in at once while the rest hang back
    int firstSpawnDelay = 45;
    int spawnDelay = 90;
    int reattachFrames = 600; // How long a dazed enemy lies before getting back up
    float reattachHealth = 0.5f; // Of full health, on getting back up
    const CharacterData* juvenile = nullptr; // Drops off a reattaching enemy now and then; none when null
    int juvenileEvery = 0; // Every this many reattachments on the screen, a juvenile appears; 0 for never
    int collectMeter = 100;
    float collectHeal = 0.3f; // Of the player's full health, given back for each one collected
    int collectScore = 100;
    int quickBonus = 100; // Extra score for collecting at once, shrinking to nothing as the reattach time runs out
    AiTier tier;
};

// One locked screen of a stage: one or two players against waves of zebra mussels. Beaten enemies lie dazed until
// a player stands over one and presses an attack to collect it, or until they reattach and stand up again. Clear
// when the quota is collected. Players share a team, so they can't hurt each other.
class Encounter
{
public:
    static constexpr int PLAYER = 0; // The first player's slot in the arena; a second player is in the next
    static constexpr int MAX_PLAYERS = 2;

    Encounter(const CharacterData& player, EncounterSettings settings, unsigned seed = 1);

    // One player for each, in slot order
    Encounter(const std::vector<const CharacterData*>& players, EncounterSettings settings, unsigned seed = 1);

    // Every enemy is this one
    Encounter(const CharacterData& player, const CharacterData& enemy, EncounterSettings settings, unsigned seed = 1);

    // Back to the start: the players alone at full health, nothing collected
    void reset();

    // A fresh screen with these settings: enemies and counts are cleared but the player keeps their health, meter
    // and place, moved inside the new screen if needed
    void startScreen(EncounterSettings settings);

    // A 1v1 on this screen: no waves, just the rival facing the player from a third of the way in, each side.
    // Returns the rival's slot. The player keeps their meter; health is left to the caller.
    int startDuel(EncounterSettings settings, const CharacterData& rival);

    // The same with a rival for each player, so two players face two rivals; returns their slots
    std::vector<int> startDuel(EncounterSettings settings, const std::vector<const CharacterData*>& rivals);

    // Players knocked out get back up beside a teammate with this share of their health, such as on a new screen
    void revivePlayers(float healthShare);

    // Widens or moves the stretch everyone is kept inside, such as while the camera slides to the next screen
    void setBounds(float left, float right);

    void tick(const InputFrame& playerInput);

    // One input for each player, in slot order
    void tick(const std::vector<InputFrame>& playerInputs);

    Arena& getArena() { return mArena; }
    const Arena& getArena() const { return mArena; }
    const EncounterSettings& getSettings() const { return mSettings; }

    int getCollected() const { return mCollected; }
    int getScore() const { return mScore; }
    int getReattaches() const { return mReattaches; }
    int getJuvenilesCollected() const { return mJuvenilesCollected; } // Extra to the quota
    bool isCleared() const { return mSpawned >= mSettings.quota && countEnemies() == 0; }
    bool isJuvenile(int slot) const { return slot >= 0 && slot < (int)mJuvenile.size() && mJuvenile[slot]; }
    int getPlayerCount() const { return mPlayerCount; }
    bool isPlayer(int slot) const { return slot >= 0 && slot < mPlayerCount; }
    bool isPlayerDefeated() const; // Every player is down
    bool isPlayerDown(int player) const;

    // The middle of the players still standing, or of everyone when all are down
    float getPlayersX() const;

    // Frames until the dazed enemy in this slot gets back up, or 0 when it isn't dazed
    int getReattachLeft(int slot) const;

    // The dazed enemy this player would collect by pressing an attack now, or -1
    int findCollectable(int player = PLAYER) const;

    // Counts collections, so a display can notice a new one; the last one's position and collector are kept for effects
    int getCollectEvents() const { return mCollectEvents; }
    float getLastCollectX() const { return mLastCollectX; }
    int getLastCollectScore() const { return mLastCollectScore; }
    int getLastCollector() const { return mLastCollector; }

    // For rollback snapshots: toId and fromId turn characters into ids and back, so the slots can be rebuilt
    template<typename V, typename ToId, typename FromId>
    void visitState(V& v, ToId toId, FromId fromId);

private:
    void spawn();
    void collect(int player, InputFrame& input);
    float nearestPlayerX(float x) const; // Of the players still standing
    int addEnemy(const CharacterData& data, float x, int facing, bool juvenile);
    void removeEnemies();
    int countEnemies() const;
    std::vector<bool> chooseAttackers() const;

    EncounterSettings mSettings;
    unsigned mSeed;
    int mPlayerCount = 1;
    Arena mArena;
    std::vector<CopyPtr<EnemyAI>> mBrains; // By slot; empty for the player
    std::vector<int> mDazedFrames; // By slot
    std::vector<bool> mJuvenile; // By slot
    int mJuvenilesCollected = 0;
    int mSpawned = 0;
    int mBrainsMade = 0; // Seeds each new brain differently
    int mSpawnTimer = 0;
    int mCollected = 0;
    int mScore = 0;
    int mReattaches = 0;
    int mCollectEvents = 0;
    float mLastCollectX = 0.0f;
    int mLastCollectScore = 0;
    int mLastCollector = PLAYER;
};

template<typename V, typename ToId, typename FromId>
void Encounter::visitState(V& v, ToId toId, FromId fromId)
{
    EncounterSettings& settings = mSettings;
    v.value(settings.left);
    v.value(settings.right);
    v.value(settings.quota);
    std::size_t enemies = settings.enemies.size();
    v.count(enemies);
    if constexpr (V::READING)
    {
        settings.enemies.assign(enemies, nullptr);
    }
    for (const CharacterData*& pEnemy : settings.enemies)
    {
        int id = toId(pEnemy);
        v.value(id);
        if constexpr (V::READING)
        {
            pEnemy = fromId(id);
        }
    }
    if constexpr (V::READING)
    {
        settings.enemies.erase(std::remove(settings.enemies.begin(), settings.enemies.end(), nullptr), settings.enemies.end());
    }
    v.value(settings.maxOnScreen);
    v.value(settings.attackers);
    v.value(settings.firstSpawnDelay);
    v.value(settings.spawnDelay);
    v.value(settings.reattachFrames);
    v.value(settings.reattachHealth);
    int juvenile = toId(settings.juvenile);
    v.value(juvenile);
    if constexpr (V::READING)
    {
        settings.juvenile = fromId(juvenile);
    }
    v.value(settings.juvenileEvery);
    v.value(settings.collectMeter);
    v.value(settings.collectHeal);
    v.value(settings.collectScore);
    v.value(settings.quickBonus);
    v.value(settings.tier);
    v.value(mSeed);
    v.value(mPlayerCount);

    mArena.visitLayout(v, toId, fromId);
    mArena.visitState(v);
    const CharacterData& playerData = mArena.getFighter(PLAYER).getData();
    std::size_t slots = mBrains.size();
    v.count(slots);
    if constexpr (V::READING)
    {
        mBrains.resize(slots);
        mDazedFrames.assign(slots, 0);
        mJuvenile.assign(slots, false);
    }
    for (std::size_t slot = 0; slot < slots; ++slot)
    {
        bool present = mBrains[slot] != nullptr;
        v.value(present);
        if constexpr (V::READING)
        {
            if (!present)
            {
                mBrains[slot].reset();
            }
            else if (mBrains[slot] == nullptr)
            {
                mBrains[slot] = std::make_unique<EnemyAI>(settings.tier, 1u);
            }
        }
        if (present)
        {
            mBrains[slot]->visitState(v, playerData);
        }
        v.value(mDazedFrames[slot]);
        bool isJuvenile = mJuvenile[slot];
        v.value(isJuvenile);
        mJuvenile[slot] = isJuvenile;
    }
    v.value(mJuvenilesCollected);
    v.value(mSpawned);
    v.value(mBrainsMade);
    v.value(mSpawnTimer);
    v.value(mCollected);
    v.value(mScore);
    v.value(mReattaches);
    v.value(mCollectEvents);
    v.value(mLastCollectX);
    v.value(mLastCollectScore);
    v.value(mLastCollector);
}
