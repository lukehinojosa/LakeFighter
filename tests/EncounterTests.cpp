#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <string>

#include "combat/Arena.h"
#include "combat/MoveData.h"
#include "fighters/EnemyAI.h"
#include "fighters/Fighter.h"
#include "fighters/FighterPose.h"
#include "stage/Encounter.h"

namespace
{
    // A jab that reaches across the screen, so positions only matter where a test says so
    const char* const kHitter = R"(
character:
  name: "Hitter"
  health: 500
moves:
  stand_ls:
    startup: 2
    active: 2
    recovery: 6
    damage: 40
    hitstun: 12
    blockstun: 10
    hitstop: 0
    hitboxes:
      - box: [0, 0, 400, 150]
)";

    // An enemy with no moves of its own, so it can't interfere
    const char* const kMussel = R"(
character:
  name: "Mussel"
  health: 100
  on_defeat: daze
)";

    // The same, but it always walks in, so it never backs into a block and a single jab always lands
    const char* const kTarget = R"(
character:
  name: "Target"
  health: 100
  on_defeat: daze
ai:
  spacing: [0, 0]
  wait: [0, 0]
)";

    CharacterData load(const char* text)
    {
        CharacterData data;
        std::string error = loadCharacterText(text, data);
        REQUIRE(error.empty());
        return data;
    }

    InputFrame pressing(Button button)
    {
        InputFrame input;
        input.held = maskOf(button);
        input.pressed = maskOf(button);
        return input;
    }

    void run(Arena& arena, int steps)
    {
        for (int step = 0; step < steps; ++step)
        {
            arena.tick(std::vector<InputFrame>{});
        }
    }

    void run(Encounter& encounter, int steps)
    {
        for (int step = 0; step < steps; ++step)
        {
            encounter.tick(InputFrame{});
        }
    }

    int firstEnemy(const Encounter& encounter)
    {
        for (int slot = 0; slot < encounter.getArena().getSlotCount(); ++slot)
        {
            if (slot != Encounter::PLAYER && encounter.getArena().isActive(slot))
            {
                return slot;
            }
        }
        return -1;
    }

    // Puts an enemy next to the player on 1 health and knocks it out with a jab
    int dazeEnemy(Encounter& encounter)
    {
        Arena& arena = encounter.getArena();
        int slot = firstEnemy(encounter);
        REQUIRE(slot >= 0);
        Fighter& enemy = arena.getFighter(slot);
        enemy.setX(arena.getFighter(Encounter::PLAYER).getX() + 40.0f);
        enemy.setHealth(1);
        encounter.tick(pressing(Button::LS));
        for (int step = 0; step < 120 && enemy.getState() != FighterState::Dazed; ++step)
        {
            encounter.tick(InputFrame{});
        }
        REQUIRE(enemy.getState() == FighterState::Dazed);
        return slot;
    }

    EncounterSettings quickSettings()
    {
        EncounterSettings settings;
        settings.firstSpawnDelay = 1;
        settings.spawnDelay = 1;
        settings.quota = 2;
        settings.maxOnScreen = 1;
        settings.reattachFrames = 100;
        return settings;
    }
}

TEST_CASE("An attack hits every opponent it touches but never a teammate")
{
    CharacterData hitter = load(kHitter);
    CharacterData mussel = load(kMussel);
    Arena arena(Arena::Settings{});
    int player = arena.addFighter(hitter, 700.0f, 1, 0);
    int first = arena.addFighter(mussel, 740.0f, -1, 1);
    int second = arena.addFighter(mussel, 780.0f, -1, 1);
    int ally = arena.addFighter(hitter, 820.0f, -1, 0);

    arena.tick(std::vector<InputFrame>{ pressing(Button::LS) });
    run(arena, 4);
    CHECK(arena.getFighter(first).getHealth() < 100);
    CHECK(arena.getFighter(second).getHealth() < 100);
    CHECK(arena.getFighter(ally).getHealth() == 500);
    CHECK(arena.getFighter(player).getHealth() == 500);
}

TEST_CASE("Freed slots are reused and their fighters stop counting")
{
    CharacterData hitter = load(kHitter);
    CharacterData mussel = load(kMussel);
    Arena arena(Arena::Settings{});
    arena.addFighter(hitter, 700.0f, 1, 0);
    int enemy = arena.addFighter(mussel, 760.0f, -1, 1);
    CHECK(arena.findTarget(0) == enemy);
    arena.removeFighter(enemy);
    CHECK_FALSE(arena.isActive(enemy));
    CHECK(arena.findTarget(0) == -1);
    CHECK(arena.addFighter(mussel, 760.0f, -1, 1) == enemy);
}

TEST_CASE("Beaten enemies lie dazed, beaten players are knocked out")
{
    CharacterData hitter = load(kHitter);
    CharacterData mussel = load(kMussel);
    Arena arena(hitter, mussel);
    arena.getFighter(1).setHealth(1);
    arena.tick(pressing(Button::LS), InputFrame{});
    run(arena, 80);
    CHECK(arena.getFighter(1).getState() == FighterState::Dazed);
    CHECK(arena.getFighter(1).isDefeated());
    CHECK(arena.findTarget(0) == -1);

    Arena reversed(hitter, hitter);
    reversed.getFighter(1).setHealth(1);
    reversed.tick(pressing(Button::LS), InputFrame{});
    run(reversed, 80);
    CHECK(reversed.getFighter(1).getState() == FighterState::KO);
}

TEST_CASE("Chip damage never finishes a fighter")
{
    CharacterData hitter = load(kHitter);
    Fighter fighter(hitter, 0.0f, 1);
    fighter.setHealth(1);
    HitData hit;
    hit.damage = 120;
    fighter.receiveHit(hit, MoveKind::Special, -1, true);
    CHECK(fighter.getHealth() == 1);
}

TEST_CASE("Enemies arrive one at a time up to the limit on screen")
{
    CharacterData hitter = load(kHitter);
    CharacterData mussel = load(kMussel);
    EncounterSettings settings = quickSettings();
    settings.firstSpawnDelay = 30;
    settings.maxOnScreen = 2;
    settings.quota = 5;
    Encounter encounter(hitter, mussel, settings);
    run(encounter, 29);
    CHECK(firstEnemy(encounter) == -1);
    run(encounter, 1);
    CHECK(firstEnemy(encounter) > 0);
    run(encounter, 60);
    int enemies = 0;
    for (int slot = 1; slot < encounter.getArena().getSlotCount(); ++slot)
    {
        enemies += encounter.getArena().isActive(slot) ? 1 : 0;
    }
    CHECK(enemies == 2);
}

TEST_CASE("Pressing an attack over a dazed enemy collects it instead of attacking")
{
    CharacterData hitter = load(kHitter);
    CharacterData mussel = load(kTarget);
    EncounterSettings settings = quickSettings();
    settings.spawnDelay = 500; // So the freed slot isn't refilled straight away
    Encounter encounter(hitter, mussel, settings);
    run(encounter, 2);
    int slot = dazeEnemy(encounter);
    Arena& arena = encounter.getArena();
    arena.getFighter(slot).setX(arena.getFighter(Encounter::PLAYER).getX() + 10.0f);
    Fighter& player = arena.getFighter(Encounter::PLAYER);
    int meter = player.getMeter();
    player.setHealth(100);
    REQUIRE(encounter.findCollectable() == slot);

    encounter.tick(pressing(Button::MF));
    CHECK_FALSE(arena.isActive(slot));
    CHECK(encounter.getCollected() == 1);
    CHECK(encounter.getScore() > 100);
    CHECK(player.getMeter() >= meter + 100);
    CHECK(player.getState() != FighterState::Attack);
    CHECK(player.getHealth() == 100 + (int)std::lround(player.getMaxHealth() * settings.collectHeal));
}

TEST_CASE("Collecting heals the player, but never past full health")
{
    CharacterData hitter = load(kHitter);
    CharacterData mussel = load(kTarget);
    EncounterSettings settings = quickSettings();
    settings.spawnDelay = 500;
    Encounter encounter(hitter, mussel, settings);
    run(encounter, 2);
    int slot = dazeEnemy(encounter);
    Arena& arena = encounter.getArena();
    Fighter& player = arena.getFighter(Encounter::PLAYER);
    arena.getFighter(slot).setX(player.getX() + 10.0f);
    player.setHealth(player.getMaxHealth() - 10);
    REQUIRE(encounter.findCollectable() == slot);

    encounter.tick(pressing(Button::MF));
    CHECK(encounter.getCollected() == 1);
    CHECK(player.getHealth() == player.getMaxHealth());
}

TEST_CASE("Bodies out of reach can't be collected")
{
    CharacterData hitter = load(kHitter);
    CharacterData mussel = load(kTarget);
    Encounter encounter(hitter, mussel, quickSettings());
    run(encounter, 2);
    int slot = dazeEnemy(encounter);
    Arena& arena = encounter.getArena();
    arena.getFighter(slot).setX(arena.getFighter(Encounter::PLAYER).getX() + 90.0f);
    CHECK(encounter.findCollectable() == -1);
}

TEST_CASE("A dazed enemy left lying reattaches with part of its health")
{
    CharacterData hitter = load(kHitter);
    CharacterData mussel = load(kTarget);
    Encounter encounter(hitter, mussel, quickSettings());
    run(encounter, 2);
    int slot = dazeEnemy(encounter);
    CHECK(encounter.getReattachLeft(slot) > 0);
    run(encounter, 100);
    const Fighter& enemy = encounter.getArena().getFighter(slot);
    CHECK(enemy.getState() != FighterState::Dazed);
    CHECK(enemy.getHealth() == 50);
    CHECK(encounter.getReattaches() == 1);
}

TEST_CASE("Collecting the quota clears the encounter")
{
    CharacterData hitter = load(kHitter);
    CharacterData mussel = load(kTarget);
    Encounter encounter(hitter, mussel, quickSettings());
    for (int round = 0; round < 2; ++round)
    {
        run(encounter, 2);
        int slot = dazeEnemy(encounter);
        Arena& arena = encounter.getArena();
        arena.getFighter(slot).setX(arena.getFighter(Encounter::PLAYER).getX() + 10.0f);
        run(encounter, 10);
        encounter.tick(pressing(Button::LS));
    }
    CHECK(encounter.getCollected() == 2);
    CHECK(encounter.isCleared());
    run(encounter, 30);
    CHECK(firstEnemy(encounter) == -1);
}

TEST_CASE("The AI walks toward its target and guards attacks it sees coming")
{
    CharacterData hitter = load(kHitter);
    CharacterData mussel = load(kMussel);
    Arena arena(Arena::Settings{});
    arena.addFighter(hitter, 500.0f, 1, 0);
    int enemy = arena.addFighter(mussel, 800.0f, -1, 1);

    AiTier tier;
    tier.reaction = 4;
    tier.blockChance = 1.0f;
    EnemyAI brain(tier, 7);
    CHECK(brain.think(arena, enemy, true).direction == 4);

    arena.tick(std::vector<InputFrame>{ pressing(Button::LS) });
    int direction = 5;
    for (int step = 0; step < 6; ++step)
    {
        direction = brain.think(arena, enemy, true).direction;
    }
    CHECK(direction == 6); // Away from the player, who is to the left
}

TEST_CASE("Enemies without the turn to attack keep their distance")
{
    CharacterData hitter = load(kHitter);
    CharacterData mussel = load(kMussel);
    Arena arena(Arena::Settings{});
    arena.addFighter(hitter, 500.0f, 1, 0);
    int enemy = arena.addFighter(mussel, 540.0f, -1, 1);
    AiTier tier;
    tier.reaction = 0;
    EnemyAI brain(tier, 3);
    InputFrame input = brain.think(arena, enemy, false);
    CHECK(input.direction == 6);
    CHECK(input.pressed == 0);
}

TEST_CASE("A player among enemies keeps facing its target, and turns to one behind only by walking toward it")
{
    CharacterData hitter = load(kHitter);
    CharacterData mussel = load(kMussel);
    Arena arena(Arena::Settings{});
    int player = arena.addFighter(hitter, 700.0f, 1, 0);
    arena.setChoosesTarget(player, true);
    int right = arena.addFighter(mussel, 760.0f, -1, 1);
    int left = arena.addFighter(mussel, 600.0f, 1, 1);
    run(arena, 2);
    CHECK(arena.getChosenTarget(player) == right);
    CHECK(arena.getFighter(player).getFacing() == 1);

    // The one behind comes closer, but the player stays on its target
    arena.getFighter(left).setX(670.0f);
    run(arena, 2);
    CHECK(arena.getChosenTarget(player) == right);
    CHECK(arena.getFighter(player).getFacing() == 1);

    // A short step back doesn't turn; walking back long enough does
    InputFrame back;
    back.direction = 4;
    for (int step = 0; step < Arena::TURN_FRAMES - 2; ++step)
    {
        arena.tick(std::vector<InputFrame>{ back });
    }
    CHECK(arena.getChosenTarget(player) == right);
    CHECK(arena.getFighter(player).getFacing() == 1);
    for (int step = 0; step < 4; ++step)
    {
        arena.tick(std::vector<InputFrame>{ back });
    }
    CHECK(arena.getChosenTarget(player) == left);
    CHECK(arena.getFighter(player).getFacing() == -1);
}

TEST_CASE("With nobody to face, a fighter faces the way it walks")
{
    CharacterData hitter = load(kHitter);
    Arena arena(Arena::Settings{});
    int player = arena.addFighter(hitter, 700.0f, -1, 0);
    arena.setChoosesTarget(player, true);
    InputFrame right;
    right.direction = 6;
    arena.tick(std::vector<InputFrame>{ right });
    arena.tick(std::vector<InputFrame>{ right });
    CHECK(arena.getFighter(player).getFacing() == 1);
    run(arena, 3);
    CHECK(arena.getFighter(player).getFacing() == 1); // And keeps facing that way when it stops
    CHECK(arena.getFighter(player).getX() > 700.0f);
}

TEST_CASE("Poses follow what a fighter is doing: a waddle while walking, a lean into an attack, flat when knocked down")
{
    CharacterData hitter = load(kHitter);
    CharacterData mussel = load(kMussel);
    Arena arena(Arena::Settings{});
    int player = arena.addFighter(hitter, 700.0f, 1, 0);
    int enemy = arena.addFighter(mussel, 740.0f, -1, 1);
    CHECK(poseFor(arena.getFighter(player)).lying == 0.0f);

    InputFrame walk;
    walk.direction = 4;
    float lowest = 0.0f;
    float highest = 0.0f;
    for (int step = 0; step < 30; ++step)
    {
        arena.tick(std::vector<InputFrame>{ walk });
        lowest = std::min(lowest, poseFor(arena.getFighter(player)).tilt);
        highest = std::max(highest, poseFor(arena.getFighter(player)).tilt);
    }
    CHECK(highest - lowest > 5.0f);

    arena.tick(std::vector<InputFrame>{ pressing(Button::LS) });
    arena.tick(std::vector<InputFrame>{});
    arena.tick(std::vector<InputFrame>{});
    CHECK(poseFor(arena.getFighter(player)).tilt > 0.0f);

    arena.getFighter(enemy).setHealth(1);
    arena.getFighter(enemy).setX(arena.getFighter(player).getX() + 40.0f);
    run(arena, 20);
    arena.tick(std::vector<InputFrame>{ pressing(Button::LS) });
    run(arena, 60);
    CHECK(arena.getFighter(enemy).getState() == FighterState::Dazed);
    CHECK(poseFor(arena.getFighter(enemy)).lying == 1.0f);
}
