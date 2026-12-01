#pragma once

#include <memory>
#include <vector>

#include "../combat/Arena.h"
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
    int collectMeter = 100;
    int collectScore = 100;
    int quickBonus = 100; // Extra score for collecting at once, shrinking to nothing as the reattach time runs out
    AiTier tier;
};

// One locked screen of a stage: the player against waves of zebra mussels. Beaten enemies lie dazed until the
// player stands over one and presses an attack to collect it, or until they reattach and stand up again. Clear
// when the quota is collected.
class Encounter
{
public:
    static constexpr int PLAYER = 0; // The player's slot in the arena

    Encounter(const CharacterData& player, EncounterSettings settings, unsigned seed = 1);

    // Every enemy is this one
    Encounter(const CharacterData& player, const CharacterData& enemy, EncounterSettings settings, unsigned seed = 1);

    // Back to the start: the player alone at full health, nothing collected
    void reset();

    // A fresh screen with these settings: enemies and counts are cleared but the player keeps their health, meter
    // and place, moved inside the new screen if needed
    void startScreen(EncounterSettings settings);

    // Widens or moves the stretch everyone is kept inside, such as while the camera slides to the next screen
    void setBounds(float left, float right);

    void tick(const InputFrame& playerInput);

    Arena& getArena() { return mArena; }
    const Arena& getArena() const { return mArena; }
    const EncounterSettings& getSettings() const { return mSettings; }

    int getCollected() const { return mCollected; }
    int getScore() const { return mScore; }
    int getReattaches() const { return mReattaches; }
    bool isCleared() const { return mCollected >= mSettings.quota && countEnemies() == 0; }
    bool isPlayerDefeated() const;

    // Frames until the dazed enemy in this slot gets back up, or 0 when it isn't dazed
    int getReattachLeft(int slot) const;

    // The dazed enemy the player would collect by pressing an attack now, or -1
    int findCollectable() const;

    // Counts collections, so a display can notice a new one; the last one's slot position is kept for effects
    int getCollectEvents() const { return mCollectEvents; }
    float getLastCollectX() const { return mLastCollectX; }
    int getLastCollectScore() const { return mLastCollectScore; }

private:
    void spawn();
    void removeEnemies();
    int countEnemies() const;
    std::vector<bool> chooseAttackers() const;

    EncounterSettings mSettings;
    unsigned mSeed;
    Arena mArena;
    std::vector<std::unique_ptr<EnemyAI>> mBrains; // By slot; empty for the player
    std::vector<int> mDazedFrames; // By slot
    int mSpawned = 0;
    int mSpawnTimer = 0;
    int mCollected = 0;
    int mScore = 0;
    int mReattaches = 0;
    int mCollectEvents = 0;
    float mLastCollectX = 0.0f;
    int mLastCollectScore = 0;
};
