#include "Encounter.h"

#include <algorithm>
#include <cmath>

namespace
{
    const float kSpawnInset = 24.0f; // How far inside the screen edge enemies appear
    const float kScreenMargin = 8.0f; // Keeps whole bodies on screen, since they're drawn wider than their pushboxes
    const float kJuvenileOffset = 20.0f; // How far from a reattaching enemy its juvenile appears
    const float kCollectReach = 26.0f; // How far past the player's own width a body can lie and still be scooped up
    const float kPartnerGap = 40.0f; // How far apart two players start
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
    : Encounter(std::vector<const CharacterData*>{ &player }, std::move(settings), seed)
{
}

Encounter::Encounter(const std::vector<const CharacterData*>& players, EncounterSettings settings, unsigned seed)
    : mSettings(settings), mSeed(seed), mArena(arenaSettings())
{
    mPlayerCount = std::clamp((int)players.size(), 1, MAX_PLAYERS);
    for (int player = 0; player < mPlayerCount; ++player)
    {
        int slot = mArena.addFighter(*players[player], 0.0f, 1, 0);
        mArena.setChoosesTarget(slot, true);
    }
    reset();
}

Encounter::Encounter(const CharacterData& player, const CharacterData& enemy, EncounterSettings settings, unsigned seed)
    : Encounter(player, withEnemy(settings, enemy), seed)
{
}

void Encounter::reset()
{
    float middle = (mSettings.left + mSettings.right) / 2;
    for (int player = 0; player < mPlayerCount; ++player)
    {
        float offset = mPlayerCount > 1 ? ((float)player - 0.5f) * kPartnerGap : 0.0f;
        mArena.getFighter(player).reset(middle + offset, 1);
    }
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
    for (int slot = 0; slot < mPlayerCount; ++slot)
    {
        Fighter& player = mArena.getFighter(slot);
        player.setX(std::clamp(player.getX(), mArena.getBoundsLeft(), mArena.getBoundsRight()));
    }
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
    std::vector<int> slots = startDuel(std::move(settings), std::vector<const CharacterData*>{ &rival });
    return slots.front();
}

std::vector<int> Encounter::startDuel(EncounterSettings settings, const std::vector<const CharacterData*>& rivals)
{
    settings.quota = 0;
    settings.attackers = (int)rivals.size();
    settings.juvenile = nullptr;
    startScreen(std::move(settings));
    float third = (mSettings.right - mSettings.left) / 3.0f;
    std::vector<int> slots;
    for (int index = 0; index < (int)rivals.size(); ++index)
    {
        // Partners stand side by side, P1 on the left, and the first rival nearest the middle
        float back = (float)index * kPartnerGap;
        if (index < mPlayerCount)
        {
            mArena.getFighter(index).setX(mSettings.left + third - (float)(mPlayerCount - 1 - index) * kPartnerGap);
        }
        slots.push_back(addEnemy(*rivals[index], mSettings.right - third + back, -1, false));
    }
    return slots;
}

void Encounter::revivePlayers(float healthShare)
{
    for (int player = 0; player < mPlayerCount; ++player)
    {
        Fighter& fighter = mArena.getFighter(player);
        if (!fighter.isDefeated())
        {
            continue;
        }
        int meter = fighter.getMeter();
        float x = std::clamp(getPlayersX() + (player == 0 ? -1.0f : 1.0f) * kPartnerGap / 2, mArena.getBoundsLeft(), mArena.getBoundsRight());
        fighter.reset(x, 1);
        fighter.setMeter(meter);
        fighter.setHealth(std::max(1, (int)std::lround(fighter.getMaxHealth() * healthShare)));
    }
}

void Encounter::setBounds(float left, float right)
{
    mArena.setBounds(left + kScreenMargin, right - kScreenMargin);
}

void Encounter::removeEnemies()
{
    for (int slot = mPlayerCount; slot < mArena.getSlotCount(); ++slot)
    {
        mArena.removeFighter(slot);
    }
}

bool Encounter::isPlayerDefeated() const
{
    for (int player = 0; player < mPlayerCount; ++player)
    {
        if (!isPlayerDown(player))
        {
            return false;
        }
    }
    return true;
}

bool Encounter::isPlayerDown(int player) const
{
    return isPlayer(player) && mArena.getFighter(player).isDefeated();
}

float Encounter::getPlayersX() const
{
    float sum = 0.0f;
    int count = 0;
    bool anyStanding = !isPlayerDefeated();
    for (int player = 0; player < mPlayerCount; ++player)
    {
        if (!anyStanding || !isPlayerDown(player))
        {
            sum += mArena.getFighter(player).getX();
            ++count;
        }
    }
    return sum / (float)std::max(1, count);
}

float Encounter::nearestPlayerX(float x) const
{
    float best = getPlayersX();
    float bestGap = 1e9f;
    for (int player = 0; player < mPlayerCount; ++player)
    {
        float playerX = mArena.getFighter(player).getX();
        if (!isPlayerDown(player) && std::fabs(playerX - x) < bestGap)
        {
            best = playerX;
            bestGap = std::fabs(playerX - x);
        }
    }
    return best;
}

int Encounter::getReattachLeft(int slot) const
{
    if (!mArena.isActive(slot) || slot >= (int)mDazedFrames.size() || mArena.getFighter(slot).getState() != FighterState::Dazed)
    {
        return 0;
    }
    return std::max(0, mSettings.reattachFrames - mDazedFrames[slot]);
}

int Encounter::findCollectable(int collector) const
{
    if (!isPlayer(collector))
    {
        return -1;
    }
    const Fighter& player = mArena.getFighter(collector);
    float reach = player.getData().pushboxWidth / 2 + kCollectReach;
    int best = -1;
    float bestDistance = reach;
    for (int slot = 0; slot < mArena.getSlotCount(); ++slot)
    {
        if (isPlayer(slot) || !mArena.isActive(slot) || mArena.getFighter(slot).getState() != FighterState::Dazed)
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
        if (!isPlayer(slot) && mArena.isActive(slot))
        {
            ++count;
        }
    }
    return count;
}

std::vector<bool> Encounter::chooseAttackers() const
{
    // The enemies closest to a player get the turn to press in
    std::vector<std::pair<float, int>> byDistance;
    for (int slot = 0; slot < mArena.getSlotCount(); ++slot)
    {
        if (!isPlayer(slot) && mArena.isActive(slot) && !mArena.getFighter(slot).isDefeated())
        {
            float x = mArena.getFighter(slot).getX();
            byDistance.push_back({ std::fabs(x - nearestPlayerX(x)), slot });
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
    // From whichever edge is further from the players, so nobody appears on top of them
    float playerX = getPlayersX();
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
    tick(std::vector<InputFrame>{ playerInput });
}

void Encounter::collect(int collector, InputFrame& input)
{
    Fighter& player = mArena.getFighter(collector);
    FighterState state = player.getState();
    bool free = state == FighterState::Idle || state == FighterState::Walk || state == FighterState::Crouch;
    int collectable = free ? findCollectable(collector) : -1;
    if (collectable >= 0 && (input.pressed & kAttackButtons) != 0 && mArena.getHitstop() == 0 && mArena.getSuperFreeze() == 0)
    {
        mLastCollector = collector;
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
}

void Encounter::tick(const std::vector<InputFrame>& playerInputs)
{
    std::vector<InputFrame> inputs(mArena.getSlotCount());
    for (int player = 0; player < mPlayerCount; ++player)
    {
        InputFrame input = player < (int)playerInputs.size() ? playerInputs[player] : InputFrame{};
        collect(player, input);
        inputs[player] = isPlayerDown(player) ? InputFrame{} : input;
    }

    std::vector<bool> attacking = chooseAttackers();
    for (int slot = 0; slot < mArena.getSlotCount(); ++slot)
    {
        if (!isPlayer(slot) && mArena.isActive(slot) && slot < (int)mBrains.size() && mBrains[slot])
        {
            bool allowed = attacking[slot] && !isPlayerDefeated();
            inputs[slot] = mBrains[slot]->think(mArena, slot, allowed);
        }
    }
    mArena.tick(inputs);

    for (int slot = 0; slot < mArena.getSlotCount() && slot < (int)mDazedFrames.size(); ++slot)
    {
        if (isPlayer(slot) || !mArena.isActive(slot))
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
                float side = nearestPlayerX(enemy.getX()) >= enemy.getX() ? 1.0f : -1.0f;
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
