#include <doctest/doctest.h>

#include <algorithm>
#include <string>

#include "combat/Arena.h"
#include "combat/MoveData.h"
#include "fighters/Fighter.h"

namespace
{
    // Hitboxes reach far so distances in the tests don't matter, except for the throw
    const char* const kSpecialCharacter = R"(
character:
  name: "Tester"
  pushbox_width: 28
  throw_tech_window: 10
moves:
  stand_ls:
    startup: 3
    active: 2
    recovery: 7
    damage: 30
    hitstun: 12
    blockstun: 10
    hitstop: 8
    chain: true
    special_cancel: true
    hitboxes:
      - box: [0, 0, 160, 150]
  fireball:
    kind: special
    input: 236S
    startup: 10
    active: 2
    recovery: 20
    damage: 50
    hitstun: 20
    blockstun: 15
    hitstop: 6
    projectile:
      spawn_frame: 11
      speed: 4
      lifetime: 100
      origin: [20, 30]
      box: [-8, -8, 16, 16]
  rising:
    kind: special
    input: 623S
    startup: 3
    active: 8
    recovery: 10
    landing_recovery: 8
    damage: 100
    hitstun: 30
    knockdown: true
    invincible: [1, 6]
    launch: { frame: 4, up: 5, forward: 0 }
    hitboxes:
      - box: [0, 0, 120, 100]
  roll:
    kind: special
    input: "[4]6S"
    startup: 4
    active: 10
    recovery: 10
    damage: 60
    hitstun: 20
    motion:
      - frames: [2, 14]
        speed: 3
    hitboxes:
      - box: [0, 0, 30, 30]
  frenzy:
    kind: super
    input: 236236S
    meter_cost: 1000
    super_freeze: 30
    startup: 5
    active: 20
    recovery: 10
    damage: 20
    hitstun: 30
    hitstop: 2
    pushback_hit: 0
    invincible: [1, 8]
    hitboxes:
      - box: [0, 0, 160, 150]
        frames: [6, 7]
      - box: [0, 0, 160, 150]
        frames: [12, 13]
        group: 1
      - box: [0, 0, 160, 150]
        frames: [18, 19]
        group: 2
  throw:
    kind: throw
    startup: 3
    active: 2
    recovery: 20
    damage: 100
    hitstop: 0
    knockdown: true
    hitboxes:
      - box: [8, 10, 40, 40]
)";

    CharacterData loadSpecials()
    {
        CharacterData data;
        std::string error = loadCharacterText(kSpecialCharacter, data);
        REQUIRE(error.empty());
        return data;
    }

    InputFrame hold(int direction)
    {
        InputFrame frame;
        frame.direction = direction;
        return frame;
    }

    InputFrame press(ButtonMask buttons, int direction = 5)
    {
        InputFrame frame;
        frame.direction = direction;
        frame.pressed = buttons;
        frame.held = buttons;
        return frame;
    }

    // Plays the directions one frame each, pressing the buttons on the last one
    void motion(Arena& arena, const std::string& digits, ButtonMask buttons, const InputFrame& other = InputFrame{})
    {
        for (size_t i = 0; i + 1 < digits.size(); ++i)
        {
            arena.tick(hold(digits[i] - '0'), other);
        }
        arena.tick(press(buttons, digits.back() - '0'), other);
    }

    void idle(Arena& arena, int frames)
    {
        for (int i = 0; i < frames; ++i)
        {
            arena.tick(InputFrame{}, InputFrame{});
        }
    }

    Arena::Settings gapSettings(float gap)
    {
        Arena::Settings settings;
        settings.stageWidth = 3000.0f;
        settings.maxSeparation = 2000.0f;
        settings.startGap = gap;
        return settings;
    }

    std::string moveName(const Fighter& fighter)
    {
        const MoveData* pMove = fighter.getCurrentMove();
        return pMove == nullptr ? "" : pMove->name;
    }
}

TEST_CASE("Special data loads its input, kind and extras")
{
    CharacterData data = loadSpecials();
    const MoveData* pFireball = data.findMove("fireball");
    REQUIRE(pFireball != nullptr);
    CHECK(pFireball->kind == MoveKind::Special);
    CHECK(pFireball->command.motion == std::vector<int>{ 2, 3, 6 });
    CHECK(pFireball->projectile.spawnFrame == 11);

    const MoveData* pFrenzy = data.findMove("frenzy");
    REQUIRE(pFrenzy != nullptr);
    CHECK(pFrenzy->meterCost == 1000);
    CHECK(pFrenzy->hitboxes.size() == 3);
    CHECK(pFrenzy->hitboxes[2].group == 2);

    CharacterData broken;
    CHECK_FALSE(loadCharacterText("character: {}\nmoves:\n  bad:\n    kind: special\n", broken).empty());
}

TEST_CASE("A quarter circle throws a projectile that flies across and hits")
{
    CharacterData data = loadSpecials();
    Arena arena(data, data, gapSettings(200.0f));
    motion(arena, "236", maskOf(Button::LS));
    CHECK(moveName(arena.getFighter(0)) == "fireball");

    idle(arena, 10);
    REQUIRE(arena.getProjectiles().size() == 1);

    idle(arena, 60);
    CHECK(arena.getProjectiles().empty());
    CHECK(arena.getFighter(1).getHealth() == 950);
}

TEST_CASE("Pressing the button just before the motion finishes still gives the special")
{
    CharacterData data = loadSpecials();
    Arena arena(data, data, gapSettings(300.0f));
    arena.tick(press(maskOf(Button::LS)), InputFrame{});
    CHECK(moveName(arena.getFighter(0)) == "stand_ls");
    arena.tick(hold(2), InputFrame{});
    arena.tick(hold(3), InputFrame{});
    arena.tick(hold(6), InputFrame{});
    CHECK(moveName(arena.getFighter(0)) == "fireball"); // The jab became the special
}

TEST_CASE("A motion finished long after the button stays a normal")
{
    CharacterData data = loadSpecials();
    Arena arena(data, data, gapSettings(300.0f));
    arena.tick(press(maskOf(Button::LS)), InputFrame{});
    idle(arena, 7);
    arena.tick(hold(2), InputFrame{});
    arena.tick(hold(3), InputFrame{});
    arena.tick(hold(6), InputFrame{});
    idle(arena, 20);
    CHECK(arena.getProjectiles().empty());
}

TEST_CASE("Only one projectile at a time: the input falls back to a normal")
{
    CharacterData data = loadSpecials();
    Arena arena(data, data, gapSettings(1000.0f));
    motion(arena, "236", maskOf(Button::LS));
    idle(arena, 35);
    REQUIRE(arena.getProjectiles().size() == 1);

    motion(arena, "236", maskOf(Button::LS));
    CHECK(moveName(arena.getFighter(0)) == "stand_ls");
}

TEST_CASE("A normal cancels into a special when the motion is done during hitstop")
{
    CharacterData data = loadSpecials();
    Arena arena(data, data, gapSettings(100.0f));
    arena.tick(press(maskOf(Button::LS)), InputFrame{});
    idle(arena, 3);
    REQUIRE(arena.getHitstop() > 0);

    motion(arena, "236", maskOf(Button::LS));
    idle(arena, 8);
    CHECK(moveName(arena.getFighter(0)) == "fireball");
}

TEST_CASE("The super needs a full bar, and falls back to the quarter circle without one")
{
    CharacterData data = loadSpecials();
    Arena arena(data, data, gapSettings(100.0f));
    motion(arena, "236236", maskOf(Button::LS));
    CHECK(moveName(arena.getFighter(0)) == "fireball");

    arena.reset();
    arena.getFighter(0).setMeter(Fighter::METER_MAX);
    motion(arena, "236236", maskOf(Button::LS));
    CHECK(moveName(arena.getFighter(0)) == "frenzy");
    CHECK(arena.getFighter(0).getMeter() == 0);
    CHECK(arena.getSuperFreeze() == 30);

    int mostHits = 0;
    for (int i = 0; i < 70; ++i)
    {
        arena.tick(InputFrame{}, InputFrame{});
        mostHits = std::max(mostHits, arena.getFighter(1).getComboHits());
    }
    CHECK(mostHits == 3); // Each hit group lands once
}

TEST_CASE("Landing hits builds meter")
{
    CharacterData data = loadSpecials();
    Arena arena(data, data, gapSettings(100.0f));
    arena.tick(press(maskOf(Button::LS)), InputFrame{});
    idle(arena, 20);
    CHECK(arena.getFighter(0).getMeter() > 0);
    CHECK(arena.getFighter(1).getMeter() > 0);
}

TEST_CASE("An invincible rising attack goes through a jab and hits")
{
    CharacterData data = loadSpecials();
    Arena arena(data, data, gapSettings(100.0f));
    arena.tick(hold(6), InputFrame{});
    arena.tick(hold(2), InputFrame{});
    arena.tick(press(maskOf(Button::LS), 3), press(maskOf(Button::LS)));
    CHECK(moveName(arena.getFighter(0)) == "rising");
    idle(arena, 6);
    CHECK(arena.getFighter(0).getHealth() == 1000);
    CHECK(arena.getFighter(1).getHealth() < 1000);
}

TEST_CASE("A charge move needs the back charge first")
{
    CharacterData data = loadSpecials();
    Arena arena(data, data, gapSettings(300.0f));
    arena.tick(press(maskOf(Button::LS), 6), InputFrame{});
    CHECK(moveName(arena.getFighter(0)) == "stand_ls");

    arena.reset();
    for (int i = 0; i < 45; ++i)
    {
        arena.tick(hold(4), InputFrame{});
    }
    arena.tick(press(maskOf(Button::LS), 6), InputFrame{});
    CHECK(moveName(arena.getFighter(0)) == "roll");
}

TEST_CASE("A throw grabs, waits out the tech window, then knocks down")
{
    CharacterData data = loadSpecials();
    Arena arena(data, data, gapSettings(40.0f));
    arena.tick(press(maskOf(Button::LS) | maskOf(Button::LF)), InputFrame{});
    CHECK(moveName(arena.getFighter(0)) == "throw");
    idle(arena, 4);
    CHECK(arena.getFighter(1).getState() == FighterState::Grabbed);
    idle(arena, 12);
    CHECK(arena.getFighter(1).getHealth() == 900);
    CHECK(arena.getFighter(1).isInvulnerable()); // Flying or down
}

TEST_CASE("Holding back throws the opponent behind")
{
    CharacterData data = loadSpecials();
    Arena arena(data, data, gapSettings(40.0f));
    arena.tick(press(maskOf(Button::Throw), 4), InputFrame{});
    idle(arena, 16);
    CHECK(arena.getFighter(1).getX() < arena.getFighter(0).getX());
}

TEST_CASE("Pressing throw while grabbed breaks free")
{
    CharacterData data = loadSpecials();
    Arena arena(data, data, gapSettings(40.0f));
    arena.tick(press(maskOf(Button::Throw)), InputFrame{});
    idle(arena, 5);
    REQUIRE(arena.getFighter(1).getState() == FighterState::Grabbed);
    arena.tick(InputFrame{}, press(maskOf(Button::Throw)));
    CHECK(arena.getThrowTechs() == 1);
    idle(arena, 12);
    CHECK(arena.getFighter(1).getHealth() == 1000);
    CHECK(arena.getFighter(1).getX() - arena.getFighter(0).getX() > 40.0f);
}

TEST_CASE("Throws can't grab a fighter in blockstun")
{
    CharacterData data = loadSpecials();
    Arena arena(data, data, gapSettings(40.0f));
    arena.getFighter(1).receiveHit(HitData{ 0, 20, 20, 0, 0.0f, 0.0f, Guard::Mid, false }, MoveKind::Normal, 1, true);
    REQUIRE(arena.getFighter(1).getState() == FighterState::Blockstun);
    CHECK_FALSE(arena.getFighter(1).isThrowable());
}
