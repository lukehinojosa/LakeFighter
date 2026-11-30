#include <doctest/doctest.h>

#include <cmath>
#include <string>

#include "combat/Arena.h"
#include "combat/MoveData.h"
#include "fighters/Fighter.h"

namespace
{
    // Big hitboxes so every attack reaches at the test distance; numbers match the frame advantage formula
    const char* const kTestCharacter = R"(
character:
  name: "Tester"
  health: 1000
  walk_forward: 4
  walk_back: 3
  dash_forward_frames: 18
  dash_forward_distance: 150
  prejump: 4
  jump_velocity: 17
  gravity: 0.9
  landing: 3
  knockdown_frames: 40
  getup_frames: 20
  pushbox_width: 70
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
    hitboxes:
      - box: [0, 0, 160, 150]
  crouch_lf:
    startup: 4
    active: 2
    recovery: 8
    damage: 20
    hitstun: 11
    blockstun: 9
    guard: low
    hitboxes:
      - box: [0, 0, 160, 30]
  crouch_hf:
    startup: 7
    active: 4
    recovery: 24
    damage: 90
    blockstun: 12
    guard: low
    knockdown: true
    hitboxes:
      - box: [0, 0, 160, 30]
)";

    CharacterData loadTester()
    {
        CharacterData data;
        std::string error = loadCharacterText(kTestCharacter, data);
        REQUIRE(error.empty());
        return data;
    }

    InputFrame hold(int direction)
    {
        InputFrame frame;
        frame.direction = direction;
        return frame;
    }

    InputFrame press(Button button, int direction = 5)
    {
        InputFrame frame;
        frame.direction = direction;
        frame.pressed = maskOf(button);
        frame.held = frame.pressed;
        return frame;
    }

    void run(Arena& arena, int frames, const InputFrame& first, const InputFrame& second)
    {
        for (int i = 0; i < frames; ++i)
        {
            arena.tick(first, second);
        }
    }

    Arena::Settings closeSettings()
    {
        Arena::Settings settings;
        settings.startGap = 100.0f;
        return settings;
    }

    // Far enough apart that nothing reaches, on a stage wide enough not to get in the way
    Arena::Settings farSettings(float gap)
    {
        Arena::Settings settings;
        settings.stageWidth = 3000.0f;
        settings.maxSeparation = 2000.0f;
        settings.startGap = gap;
        return settings;
    }
}

TEST_CASE("Character data loads moves and fills in defaults")
{
    CharacterData data = loadTester();
    CHECK(data.name == "Tester");
    REQUIRE(data.moves.size() == 3);

    const MoveData* pJab = data.findMove("stand_ls");
    REQUIRE(pJab != nullptr);
    CHECK(pJab->totalFrames() == 12);
    CHECK(pJab->firstActive() == 4);
    CHECK(pJab->chain);
    CHECK_FALSE(pJab->foot);
    REQUIRE(pJab->hitboxes.size() == 1);
    CHECK(pJab->hitboxes[0].first == 4);
    CHECK(pJab->hitboxes[0].last == 5);
    REQUIRE(pJab->hurtboxes.size() == 1); // Made from the hitbox since none were listed
    CHECK(pJab->hurtboxes[0].last == 5 + 7 / 2);

    CHECK(data.findMove("crouch_lf")->guard == Guard::Low);
    CHECK(data.findMove("crouch_lf")->foot);
    CHECK(data.findMove("nothing") == nullptr);
}

TEST_CASE("Bad character data reports an error and leaves the old data alone")
{
    CharacterData data = loadTester();
    std::string error = loadCharacterText("character:\n  name: X\nmoves:\n  a:\n    guard: sideways\n", data);
    CHECK_FALSE(error.empty());
    CHECK(data.name == "Tester");
    CHECK_FALSE(loadCharacterText("moves: {}", data).empty());
}

TEST_CASE("A whiffed normal lasts exactly its total frames")
{
    CharacterData data = loadTester();
    Arena arena(data, data, farSettings(700.0f));
    Fighter& player = arena.getFighter(0);

    arena.tick(press(Button::LS), hold(5));
    CHECK(player.getState() == FighterState::Attack);
    CHECK(player.getMoveFrame() == 1);

    run(arena, 11, hold(5), hold(5));
    CHECK(player.getState() == FighterState::Attack);
    CHECK(player.getMoveFrame() == 12);

    arena.tick(hold(5), hold(5));
    CHECK(player.getState() == FighterState::Idle);
    CHECK(player.wasActionableThisStep());
}

TEST_CASE("Frame advantage matches the frame data on hit and on block")
{
    CharacterData data = loadTester();

    SUBCASE("hit")
    {
        Arena arena(data, data, closeSettings());
        arena.tick(press(Button::LS), hold(5));
        run(arena, 60, hold(5), hold(5));
        REQUIRE(arena.getAdvantage().valid);
        CHECK_FALSE(arena.getAdvantage().blocked);
        CHECK(arena.getAdvantage().frames == 12 - (2 - 1 + 7));
        CHECK(arena.getFighter(1).getHealth() == 970);
    }

    SUBCASE("block")
    {
        Arena arena(data, data, closeSettings());
        arena.tick(press(Button::LS), hold(6)); // The dummy faces left, so holding right is holding back
        run(arena, 60, hold(5), hold(6));
        REQUIRE(arena.getAdvantage().valid);
        CHECK(arena.getAdvantage().blocked);
        CHECK(arena.getAdvantage().frames == 10 - (2 - 1 + 7));
        CHECK(arena.getFighter(1).getHealth() == 1000);
    }
}

TEST_CASE("Lows must be blocked crouching")
{
    CharacterData data = loadTester();

    SUBCASE("standing block fails")
    {
        Arena arena(data, data, closeSettings());
        arena.tick(press(Button::LF, 2), hold(6));
        run(arena, 10, hold(2), hold(6));
        CHECK(arena.getFighter(1).getHealth() == 980);
    }

    SUBCASE("crouching block holds")
    {
        Arena arena(data, data, closeSettings());
        arena.tick(press(Button::LF, 2), hold(3));
        run(arena, 6, hold(2), hold(3));
        CHECK(arena.getFighter(1).getState() == FighterState::Blockstun);
        CHECK(arena.getFighter(1).getHealth() == 1000);
    }
}

TEST_CASE("Guard rules follow stance and direction")
{
    CharacterData data = loadTester();
    Fighter fighter(data, 500.0f, 1);
    OpponentView opponent{ 700.0f, true };

    fighter.update(hold(4), opponent);
    CHECK(fighter.canBlock(Guard::Mid));
    CHECK(fighter.canBlock(Guard::High));
    CHECK_FALSE(fighter.canBlock(Guard::Low));
    CHECK(fighter.isGuarding()); // An attack is coming, so holding back guards instead of walking

    fighter.update(hold(1), opponent);
    CHECK(fighter.canBlock(Guard::Mid));
    CHECK(fighter.canBlock(Guard::Low));
    CHECK_FALSE(fighter.canBlock(Guard::High));

    fighter.update(hold(6), opponent);
    CHECK_FALSE(fighter.canBlock(Guard::Mid));
}

TEST_CASE("A light normal chains into another when pressed during hitstop")
{
    CharacterData data = loadTester();
    Arena arena(data, data, closeSettings());
    arena.tick(press(Button::LS), hold(5));
    run(arena, 3, hold(5), hold(5));
    REQUIRE(arena.getHitstop() > 0);

    arena.tick(press(Button::LS), hold(5));
    run(arena, 20, hold(5), hold(5));
    CHECK(arena.getFighter(1).getComboHits() == 2);
}

TEST_CASE("Jumping leaves the ground and lands again")
{
    CharacterData data = loadTester();
    Arena arena(data, data, farSettings(700.0f));
    Fighter& player = arena.getFighter(0);

    arena.tick(hold(8), hold(5));
    CHECK(player.getState() == FighterState::PreJump);
    run(arena, 4, hold(5), hold(5));
    CHECK(player.getState() == FighterState::Air);
    CHECK(player.getY() > 0.0f);

    float highest = 0.0f;
    int frames = 0;
    while (player.getState() == FighterState::Air && frames < 100)
    {
        arena.tick(hold(5), hold(5));
        highest = std::max(highest, player.getY());
        ++frames;
    }
    CHECK(player.getState() == FighterState::Landing);
    CHECK(player.getY() == 0.0f);
    CHECK(highest == doctest::Approx(17.0f * 17.0f / (2.0f * 0.9f)).epsilon(0.1));
}

TEST_CASE("Tapping forward twice dashes")
{
    CharacterData data = loadTester();
    Arena arena(data, data, farSettings(900.0f));
    Fighter& player = arena.getFighter(0);
    float start = player.getX();

    arena.tick(hold(6), hold(5));
    arena.tick(hold(5), hold(5));
    arena.tick(hold(6), hold(5));
    CHECK(player.getState() == FighterState::Dash);
    run(arena, 18, hold(5), hold(5));
    CHECK(player.getState() == FighterState::Idle);
    CHECK(player.getX() - start == doctest::Approx(4.0f + 150.0f).epsilon(0.01)); // One walk step, then the dash
}

TEST_CASE("A sweep knocks down and the fallen fighter can't be hit")
{
    CharacterData data = loadTester();
    Arena arena(data, data, closeSettings());
    arena.tick(press(Button::HF, 2), hold(5));
    run(arena, 7 + 12, hold(2), hold(5));
    const Fighter& dummy = arena.getFighter(1);
    CHECK((dummy.getState() == FighterState::AirHit || dummy.getState() == FighterState::Knockdown));
    CHECK(dummy.isInvulnerable());
    CHECK(dummy.getHurtboxes().empty());
}
