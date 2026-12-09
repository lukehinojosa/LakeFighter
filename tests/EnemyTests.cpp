#include <doctest/doctest.h>

#include <string>
#include <vector>

#include "combat/Arena.h"
#include "combat/MoveData.h"
#include "fighters/EnemyAI.h"
#include "fighters/Fighter.h"
#include "stage/Encounter.h"
#include "stage/StageData.h"

namespace
{
    const std::string kConfig = LAKE_CONFIG_DIR;

    // A jab that reaches across the screen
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

    const char* const kArmored = R"(
character:
  name: "Armored"
  health: 500
moves:
  stand_hs:
    startup: 20
    active: 2
    recovery: 10
    damage: 50
    hitstun: 20
    blockstun: 10
    armor: [1, 20]
    hitboxes:
      - box: [10, 20, 20, 20]
)";

    const char* const kGrabber = R"(
character:
  name: "Grabber"
  health: 500
moves:
  crush:
    kind: throw
    input: 236HF
    startup: 3
    active: 3
    recovery: 20
    damage: 150
    hitstop: 0
    knockdown: true
    hitboxes:
      - box: [8, 10, 30, 40]
  reel:
    kind: throw
    input: 214HS
    startup: 24
    active: 3
    recovery: 20
    damage: 100
    hitstop: 0
    knockdown: true
    pull:
      frames: [4, 24]
      range: 200
      speed: 6
    hitboxes:
      - box: [8, 10, 26, 40]
)";

    const char* const kSpitty = R"(
character:
  name: "Spitty"
  health: 200
moves:
  spit:
    kind: special
    input: 236HS
    startup: 5
    active: 2
    recovery: 20
    damage: 30
    hitstun: 10
    blockstun: 8
    projectile:
      spawn_frame: 6
      speed: 3
      lifetime: 100
ai:
  spacing: [0, 999]
  attacks:
    - { move: spit, range: [0, 999] }
)";

    const char* const kJumper = R"(
character:
  name: "Jumper"
  health: 200
moves:
  jump_hf:
    startup: 5
    active: 6
    recovery: 6
    damage: 50
    hitstun: 14
    blockstun: 10
    guard: high
    hitboxes:
      - box: [8, -8, 28, 16]
ai:
  spacing: [0, 999]
  attacks:
    - { move: jump_hf, range: [50, 200] }
)";

    const char* const kMussel = R"(
character:
  name: "Mussel"
  health: 100
  on_defeat: daze
ai:
  spacing: [0, 0] # Always walks in, so it never backs into a block
  wait: [0, 0]
)";

    const char* const kJuvenile = R"(
character:
  name: "Juvenile"
  health: 40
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

    CharacterData loadFile(const std::string& name)
    {
        CharacterData data;
        std::string error = loadCharacterFile(kConfig + "/characters/" + name + ".yaml", data);
        INFO(error);
        REQUIRE(error.empty());
        return data;
    }

    InputFrame pressing(Button button, int direction = 5)
    {
        InputFrame input;
        input.direction = direction;
        input.held = maskOf(button);
        input.pressed = maskOf(button);
        return input;
    }

    InputFrame holding(int direction)
    {
        InputFrame input;
        input.direction = direction;
        return input;
    }

    void run(Arena& arena, int steps)
    {
        for (int step = 0; step < steps; ++step)
        {
            arena.tick(InputFrame{}, InputFrame{});
        }
    }

    // Enters a motion facing right, two frames per step, with the button on the last
    void enterMotion(Arena& arena, const std::vector<int>& motion, Button button)
    {
        for (size_t step = 0; step < motion.size(); ++step)
        {
            arena.tick(holding(motion[step]), InputFrame{});
            bool last = step + 1 == motion.size();
            arena.tick(last ? pressing(button, motion[step]) : holding(motion[step]), InputFrame{});
        }
    }
}

TEST_CASE("Every character and stage file loads, and every enemy a stage names has a file")
{
    for (const char* name : { "lampsilis", "striker", "veliger", "lasher", "spitter", "colony", "dreissena" })
    {
        CAPTURE(name);
        loadFile(name);
    }
    for (const char* file : { "stage1", "stage2", "stage3", "stage4" })
    {
        CAPTURE(file);
        StageData stage;
        std::string error = loadStageFile(kConfig + "/stages/" + file + ".yaml", stage);
        INFO(error);
        REQUIRE(error.empty());
        std::vector<std::string> names;
        for (const std::string& extra : { stage.juvenile, stage.finale.rival })
        {
            if (!extra.empty())
            {
                names.push_back(extra);
            }
        }
        for (const ScreenData& screen : stage.screens)
        {
            names.insert(names.end(), screen.enemies.begin(), screen.enemies.end());
        }
        for (const std::string& name : names)
        {
            CAPTURE(name);
            loadFile(name);
        }
    }
}

TEST_CASE("An AI move list naming a missing move is rejected")
{
    CharacterData data;
    std::string error = loadCharacterText("character:\n  name: x\nai:\n  attacks:\n    - { move: nothing, range: [0, 50] }\n", data);
    CHECK_FALSE(error.empty());
}

TEST_CASE("Armor soaks the first hit of a move, and the second one lands")
{
    CharacterData armored = load(kArmored);
    CharacterData hitter = load(kHitter);
    Arena arena(armored, hitter);
    Fighter& brute = arena.getFighter(0);
    arena.tick(pressing(Button::HS), InputFrame{});
    arena.tick(InputFrame{}, pressing(Button::LS));
    run(arena, 3);
    CHECK(brute.getHealth() == 460);
    CHECK(brute.getState() == FighterState::Attack);
    CHECK(brute.getArmorFlash() > 0);

    run(arena, 6);
    arena.tick(InputFrame{}, pressing(Button::LS));
    run(arena, 3);
    CHECK(brute.getHealth() == 420);
    CHECK(brute.getState() == FighterState::Hitstun);
}

TEST_CASE("A command grab is entered with its motion and throws whoever is close")
{
    CharacterData grabber = load(kGrabber);
    CharacterData hitter = load(kHitter);
    Arena arena(grabber, hitter);
    arena.getFighter(1).setX(arena.getFighter(0).getX() + 40.0f);
    enterMotion(arena, { 2, 3, 6 }, Button::HF);
    run(arena, 30);
    CHECK(arena.getFighter(1).getHealth() == 350);
}

TEST_CASE("A thread pull reels the opponent in from range and grabs them")
{
    CharacterData grabber = load(kGrabber);
    CharacterData hitter = load(kHitter);
    Arena arena(grabber, hitter);
    arena.getFighter(1).setX(arena.getFighter(0).getX() + 130.0f);
    enterMotion(arena, { 2, 1, 4 }, Button::HS);
    run(arena, 60);
    CHECK(arena.getFighter(1).getHealth() == 400);
}

TEST_CASE("A veliger sits under standing attacks but low attacks reach it")
{
    CharacterData lampsilis = loadFile("lampsilis");
    CharacterData veliger = loadFile("veliger");
    Arena arena(lampsilis, veliger);
    Fighter& small = arena.getFighter(1);
    small.setX(arena.getFighter(0).getX() + 30.0f);
    arena.tick(pressing(Button::LS), InputFrame{});
    run(arena, 30);
    CHECK(small.getHealth() == small.getMaxHealth());

    small.setX(arena.getFighter(0).getX() + 30.0f);
    arena.tick(pressing(Button::LF, 2), InputFrame{});
    run(arena, 30);
    CHECK(small.getHealth() < small.getMaxHealth());
}

TEST_CASE("The AI enters a special's motion the right way round when facing left")
{
    CharacterData hitter = load(kHitter);
    CharacterData spitty = load(kSpitty);
    Arena arena(Arena::Settings{});
    arena.addFighter(hitter, 500.0f, 1, 0);
    int enemy = arena.addFighter(spitty, 700.0f, -1, 1);
    AiTier tier;
    tier.reaction = 0;
    tier.aggression = 1.0f;
    tier.decisionFrames = 1;
    EnemyAI brain(tier, 11);
    bool spat = false;
    for (int step = 0; step < 90 && !spat; ++step)
    {
        std::vector<InputFrame> inputs(2);
        inputs[enemy] = brain.think(arena, enemy, true);
        arena.tick(inputs);
        for (const Arena::Projectile& projectile : arena.getProjectiles())
        {
            spat = spat || (projectile.owner == enemy && projectile.facing == -1);
        }
    }
    CHECK(spat);
}

TEST_CASE("The AI jumps in before its jump attack")
{
    CharacterData hitter = load(kHitter);
    CharacterData jumper = load(kJumper);
    Arena arena(Arena::Settings{});
    arena.addFighter(hitter, 500.0f, 1, 0);
    int enemy = arena.addFighter(jumper, 620.0f, -1, 1);
    AiTier tier;
    tier.reaction = 0;
    tier.aggression = 1.0f;
    EnemyAI brain(tier, 5);
    bool kickedInAir = false;
    for (int step = 0; step < 90 && !kickedInAir; ++step)
    {
        std::vector<InputFrame> inputs(2);
        inputs[enemy] = brain.think(arena, enemy, true);
        arena.tick(inputs);
        const Fighter& me = arena.getFighter(enemy);
        kickedInAir = me.isAirborne() && me.getCurrentMove() != nullptr && me.getCurrentMove()->name == "jump_hf";
    }
    CHECK(kickedInAir);
}

TEST_CASE("Reattaching enemies drop juveniles that are collected on top of the quota")
{
    CharacterData hitter = load(kHitter);
    CharacterData mussel = load(kMussel);
    CharacterData juvenile = load(kJuvenile);
    EncounterSettings settings;
    settings.firstSpawnDelay = 1;
    settings.spawnDelay = 1;
    settings.quota = 1;
    settings.maxOnScreen = 1;
    settings.reattachFrames = 60;
    settings.juvenile = &juvenile;
    settings.juvenileEvery = 1;
    settings.tier.blockChance = 0.0f;
    Encounter encounter(hitter, mussel, settings);
    Arena& arena = encounter.getArena();
    Fighter& player = arena.getFighter(Encounter::PLAYER);
    encounter.tick(InputFrame{});
    encounter.tick(InputFrame{});

    // Knock the first enemy out and leave it until it reattaches
    int first = -1;
    for (int slot = 1; slot < arena.getSlotCount(); ++slot)
    {
        first = arena.isActive(slot) ? slot : first;
    }
    REQUIRE(first > 0);
    arena.getFighter(first).setX(player.getX() + 40.0f);
    arena.getFighter(first).setHealth(1);
    encounter.tick(pressing(Button::LS));
    for (int step = 0; step < 200 && encounter.getReattaches() == 0; ++step)
    {
        encounter.tick(InputFrame{});
    }
    REQUIRE(encounter.getReattaches() == 1);
    int small = -1;
    for (int slot = 1; slot < arena.getSlotCount(); ++slot)
    {
        small = arena.isActive(slot) && encounter.isJuvenile(slot) ? slot : small;
    }
    REQUIRE(small > 0);
    CHECK(arena.getFighter(small).getData().name == "Juvenile");
    CHECK_FALSE(encounter.isCleared());

    // Knock out and collect the juvenile
    Fighter& baby = arena.getFighter(small);
    for (int step = 0; step < 30; ++step)
    {
        encounter.tick(InputFrame{});
    }
    baby.setX(player.getX() + 40.0f);
    baby.setHealth(1);
    encounter.tick(pressing(Button::LS));
    for (int step = 0; step < 120 && baby.getState() != FighterState::Dazed; ++step)
    {
        encounter.tick(InputFrame{});
    }
    REQUIRE(baby.getState() == FighterState::Dazed);
    baby.setX(player.getX() + 10.0f);
    REQUIRE(encounter.findCollectable() == small);
    encounter.tick(pressing(Button::MF));
    CHECK(encounter.getJuvenilesCollected() == 1);
    CHECK(encounter.getCollected() == 0);
}

TEST_CASE("Up close, the AI sometimes guards before any attack comes, low as well as high")
{
    CharacterData hitter = load(kHitter);
    CharacterData striker = loadFile("striker");
    Arena arena(Arena::Settings{});
    arena.addFighter(hitter, 500.0f, 1, 0);
    int enemy = arena.addFighter(striker, 530.0f, -1, 1);
    AiTier tier;
    tier.reaction = 0;
    tier.blockChance = 1.0f;
    tier.aggression = 0.0f;
    tier.decisionFrames = 5;
    EnemyAI brain(tier, 5);
    int low = 0;
    int high = 0;
    for (int step = 0; step < 400; ++step)
    {
        InputFrame input = brain.think(arena, enemy, true);
        low += input.direction == 3 ? 1 : 0; // Down and away from the player on its left
        high += input.direction == 6 ? 1 : 0;
    }
    CHECK(low > 0);
    CHECK(high > 0);

    tier.blockChance = 0.0f;
    EnemyAI trusting(tier, 5);
    int guarded = 0;
    for (int step = 0; step < 400; ++step)
    {
        guarded += trusting.think(arena, enemy, true).direction == 3 ? 1 : 0;
    }
    CHECK(guarded == 0);
}
