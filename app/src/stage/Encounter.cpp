#include "Encounter.h"

#include <algorithm>
#include <cmath>

namespace
{
    const float kSpawnInset = 24.0f; // How far inside the screen edge enemies appear
    const float kScreenMargin = 8.0f; // Keeps whole bodies on screen, since they're drawn wider than their pushboxes
    const float kJuvenileOffset = 20.0f; // How far from a reattaching enemy its juvenile appears
    const float kCollectReach = 26.0f; // How far past the player's own width a body can lie and still be scooped up
    const ButtonMask kAttackButtons = maskOf(Button::LS) | maskOf(Button::MS) | maskOf(Button::HS) | maskOf(Button::LF) | maskOf(Button::MF) |
                                      maskOf(Button::HF);

    Arena::Settings arenaSettings()
    {
        Arena::Settings settings;
        settings.maxSeparation = 0.0f; // The locked screen keeps everyone in view instead
        settings.stageWidth = 1.0e6f; // The whole shoreline
        return settings;
    }

    EncounterSettings withEnemy(EncounterSettings settings, const CharacterData& enemy)
    {
        settings.enemies = { &enemy };
        return settings;
    }
}

Encounter::Encounter(const CharacterData& player, EncounterSettings settings, unsigned seed)
    : mSettings(settings), mSeed(seed), mArena(arenaSettings())
{
    mArena.addFighter(player, 0.0f, 1, 0);
    mArena.setChoosesTarget(PLAYER, true);
    reset();
}

Encounter::Encounter(const CharacterData& player, const CharacterData& enemy, EncounterSettings settings, unsigned seed)
    : Encounter(player, withEnemy(settings, enemy), seed)
{
}

void Encounter::reset()
{
    mArena.getFighter(PLAYER).reset((mSettings.left + mSettings.right) / 2, 1);
    startScreen(mSettings);
    mCollectEvents = 0;
}

void Encounter::startScreen(EncounterSettings settings)
{
    if (settings.enemies.empty())
    {
        settings.enemies = mSettings.enemies;
    }
    mSettings = std::move(settings);
    removeEnemies();
    mArena.clearEffects();
    setBounds(mSettings.left, mSettings.right);
    Fighter& player = mArena.getFighter(PLAYER);
    player.setX(std::clamp(player.getX(), mArena.getBoundsLeft(), mArena.getBoundsRight()));
    mBrains.clear();
    mDazedFrames.clear();
    mJuvenile.clear();
    mJuvenilesCollected = 0;
    mSpawned = 0;
    mSpawnTimer = mSettings.firstSpawnDelay;
    mCollected = 0;
    mScore = 0;
    mReattaches = 0;
}

int Encounter::startDuel(EncounterSettings settings, const CharacterData& rival)
{
    settings.quota = 0;
    settings.attackers = 1;
    settings.juvenile = nullptr;
    startScreen(std::move(settings));
    float third = (mSettings.right - mSettings.left) / 3.0f;
    mArena.getFighter(PLAYER).setX(mSettings.left + third);
    return addEnemy(rival, mSettings.right - third, -1, false);
}

void Encounter::setBounds(float left, float right)
{
    mArena.setBounds(left + kScreenMargin, right - kScreenMargin);
}

void Encounter::removeEnemies()
{
    for (int slot = 0; slot < mArena.getSlotCount(); ++slot)
    {
        if (slot != PLAYER)
        {
            mArena.removeFighter(slot);
        }
    }
}

bool Encounter::isPlayerDefeated() const
{
    return mArena.getFighter(PLAYER).isDefeated();
}

int Encounter::getReattachLeft(int slot) const
{
    if (!mArena.isActive(slot) || slot >= (int)mDazedFrames.size() || mArena.getFighter(slot).getState() != FighterState::Dazed)
    {
        return 0;
    }
    return std::max(0, mSettings.reattachFrames - mDazedFrames[slot]);
}

int Encounter::findCollectable() const
{
    const Fighter& player = mArena.getFighter(PLAYER);
    float reach = player.getData().pushboxWidth / 2 + kCollectReach;
    int best = -1;
    float bestDistance = reach;
    for (int slot = 0; slot < mArena.getSlotCount(); ++slot)
    {
        if (slot == PLAYER || !mArena.isActive(slot) || mArena.getFighter(slot).getState() != FighterState::Dazed)
        {
            continue;
        }
        float distance = std::fabs(mArena.getFighter(slot).getX() - player.getX());
        if (distance <= bestDistance)
        {
            best = slot;
            bestDistance = distance;
        }
    }
    return best;
}

int Encounter::countEnemies() const
{
    int count = 0;
    for (int slot = 0; slot < mArena.getSlotCount(); ++slot)
    {
        if (slot != PLAYER && mArena.isActive(slot))
        {
            ++count;
        }
    }
    return count;
}

std::vector<bool> Encounter::chooseAttackers() const
{
    // The enemies closest to the player get the turn to press in
    std::vector<std::pair<float, int>> byDistance;
    float playerX = mArena.getFighter(PLAYER).getX();
    for (int slot = 0; slot < mArena.getSlotCount(); ++slot)
    {
        if (slot != PLAYER && mArena.isActive(slot) && !mArena.getFighter(slot).isDefeated())
        {
            byDistance.push_back({ std::fabs(mArena.getFighter(slot).getX() - playerX), slot });
        }
    }
    std::sort(byDistance.begin(), byDistance.end());
    std::vector<bool> attacking(mArena.getSlotCount(), false);
    for (int index = 0; index < (int)byDistance.size() && index < mSettings.attackers; ++index)
    {
        attacking[byDistance[index].second] = true;
    }
    return attacking;
}

void Encounter::spawn()
{
    // From whichever edge is further from the player, so nobody appears on top of them
    float playerX = mArena.getFighter(PLAYER).getX();
    bool fromLeft = playerX - mSettings.left > mSettings.right - playerX;
    float x = fromLeft ? mSettings.left + kSpawnInset : mSettings.right - kSpawnInset;
    const CharacterData& data = *mSettings.enemies[mSpawned % mSettings.enemies.size()];
    addEnemy(data, x, fromLeft ? 1 : -1, false);
    ++mSpawned;
}

int Encounter::addEnemy(const CharacterData& data, float x, int facing, bool juvenile)
{
    int slot = mArena.addFighter(data, x, facing, 1);
    if ((int)mBrains.size() <= slot)
    {
        mBrains.resize(slot + 1);
        mDazedFrames.resize(slot + 1, 0);
        mJuvenile.resize(slot + 1, false);
    }
    ++mBrainsMade;
    mBrains[slot] = std::make_unique<EnemyAI>(mSettings.tier, mSeed + 7919u * (unsigned)mBrainsMade);
    mDazedFrames[slot] = 0;
    mJuvenile[slot] = juvenile;
    return slot;
}

void Encounter::tick(const InputFrame& playerInput)
{
    InputFrame input = playerInput;
    Fighter& player = mArena.getFighter(PLAYER);
    FighterState state = player.getState();
    bool free = state == FighterState::Idle || state == FighterState::Walk || state == FighterState::Crouch;
    int collectable = free ? findCollectable() : -1;
    if (collectable >= 0 && (input.pressed & kAttackButtons) != 0 && mArena.getHitstop() == 0 && mArena.getSuperFreeze() == 0)
    {
        int left = getReattachLeft(collectable);
        mLastCollectX = mArena.getFighter(collectable).getX();
        mArena.removeFighter(collectable);
        mBrains[collectable].reset();
        if (isJuvenile(collectable))
        {
            ++mJuvenilesCollected;
        }
        else
        {
            ++mCollected;
        }
        ++mCollectEvents;
        mLastCollectScore = mSettings.collectScore + mSettings.quickBonus * left / std::max(1, mSettings.reattachFrames);
        mScore += mLastCollectScore;
        player.addMeter(mSettings.collectMeter);
        int heal = (int)std::lround(player.getMaxHealth() * mSettings.collectHeal);
        player.setHealth(std::min(player.getMaxHealth(), player.getHealth() + heal));
        input.pressed &= (ButtonMask)~kAttackButtons; // The press scooped the body up instead of attacking
    }

    std::vector<bool> attacking = chooseAttackers();
    std::vector<InputFrame> inputs(mArena.getSlotCount());
    inputs[PLAYER] = isPlayerDefeated() ? InputFrame{} : input;
    for (int slot = 0; slot < mArena.getSlotCount(); ++slot)
    {
        if (slot != PLAYER && mArena.isActive(slot) && slot < (int)mBrains.size() && mBrains[slot])
        {
            bool allowed = attacking[slot] && !isPlayerDefeated();
            inputs[slot] = mBrains[slot]->think(mArena, slot, allowed);
        }
    }
    mArena.tick(inputs);

    for (int slot = 0; slot < mArena.getSlotCount() && slot < (int)mDazedFrames.size(); ++slot)
    {
        if (slot == PLAYER || !mArena.isActive(slot))
        {
            continue;
        }
        Fighter& enemy = mArena.getFighter(slot);
        if (enemy.getState() != FighterState::Dazed)
        {
            mDazedFrames[slot] = 0;
            continue;
        }
        if (mArena.getHitstop() == 0 && mArena.getSuperFreeze() == 0)
        {
            ++mDazedFrames[slot];
        }
        if (mDazedFrames[slot] >= mSettings.reattachFrames)
        {
            enemy.reattach((int)std::lround(enemy.getMaxHealth() * mSettings.reattachHealth));
            mDazedFrames[slot] = 0;
            ++mReattaches;
            if (mSettings.juvenile != nullptr && mSettings.juvenileEvery > 0 && mReattaches % mSettings.juvenileEvery == 0)
            {
                // It drops off on the side toward the player
                float side = mArena.getFighter(PLAYER).getX() >= enemy.getX() ? 1.0f : -1.0f;
                float x = std::clamp(enemy.getX() + side * kJuvenileOffset, mArena.getBoundsLeft(), mArena.getBoundsRight());
                addEnemy(*mSettings.juvenile, x, side > 0.0f ? 1 : -1, true);
            }
        }
    }

    if (mSpawned < mSettings.quota && !mSettings.enemies.empty() && countEnemies() < mSettings.maxOnScreen && !isPlayerDefeated())
    {
        if (--mSpawnTimer <= 0)
        {
            spawn();
            mSpawnTimer = mSettings.spawnDelay;
        }
    }
}
