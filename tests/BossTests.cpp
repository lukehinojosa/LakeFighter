#include <doctest/doctest.h>

#include <cmath>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "boss/TransectBoss.h"
#include "combat/Arena.h"
#include "combat/MoveData.h"
#include "fighters/Fighter.h"
#include "stage/StageData.h"
#include "stage/StageDirector.h"

namespace
{
    using Phase = StageDirector::Phase;

    // A jab that reaches anything on screen, and a heavy that knocks down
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
      - box: [-400, 0, 800, 150]
  stand_hs:
    startup: 2
    active: 2
    recovery: 6
    damage: 20
    hitstun: 12
    blockstun: 10
    hitstop: 0
    knockdown: true
    hitboxes:
      - box: [-400, 0, 800, 150]
)";

    const char* const kBossStage = R"(
stage:
  name: "Boss"
  start: 0
boss:
  health: 100
  rest: [100000, 100000]
  hints: ["Hello"]
)";

    CharacterData loadCharacter(const char* text)
    {
        CharacterData data;
        std::string error = loadCharacterText(text, data);
        INFO(error);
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

    // A player alone on a 384-wide screen with the hands, which never attack unless a test starts one
    struct Fight
    {
        CharacterData hitter = loadCharacter(kHitter);
        Arena arena{ Arena::Settings{ 1.0e6f, 0.0f, 120.0f } };
        int player = 0;
        BossData data;
        std::unique_ptr<TransectBoss> boss;

        explicit Fight(float playerX = 150.0f)
        {
            data.restMin = 100000;
            data.restMax = 100000;
            player = arena.addFighter(hitter, playerX, 1, 0);
            arena.setBounds(8.0f, 376.0f);
        }

        void begin()
        {
            boss = std::make_unique<TransectBoss>(arena, player, data, 0.0f, 384.0f, 3);
            run(60); // The hands reach down into place
        }

        void run(int steps, const InputFrame& input = InputFrame{})
        {
            for (int step = 0; step < steps; ++step)
            {
                boss->tick(input);
            }
        }

        // Runs until the hand reaches this state, or gives up
        bool runUntil(int hand, HandState state, int limit = 600)
        {
            for (int step = 0; step < limit; ++step)
            {
                if (boss->getHand(hand).state == state)
                {
                    return true;
                }
                boss->tick(InputFrame{});
            }
            return boss->getHand(hand).state == state;
        }

        Fighter& fighter() { return arena.getFighter(player); }
    };
}

TEST_CASE("Boss stage files read a boss section in place of screens")
{
    StageData stage;
    std::string error = loadStageText(kBossStage, stage);
    INFO(error);
    REQUIRE(error.empty());
    CHECK(stage.hasBoss);
    CHECK(stage.boss.health == 100);
    REQUIRE(stage.screens.size() == 1);
    CHECK(stage.screens[0].enemies.empty());
    CHECK(stage.screens[0].hints.size() == 1);

    StageData broken;
    CHECK_FALSE(loadStageText("stage: {name: x}\nboss: {health: 0}\n", broken).empty());
}

TEST_CASE("A smack lands on a player who stays in its shadow")
{
    Fight fight;
    fight.begin();
    REQUIRE(fight.boss->getHand(0).state == HandState::Hover);
    fight.boss->startSmack(0);
    REQUIRE(fight.runUntil(0, HandState::SmackFlat));
    fight.run(3);
    CHECK(fight.fighter().getHealth() == 500 - fight.data.smackDamage);
    CHECK(fight.fighter().getState() == FighterState::AirHit);
}

TEST_CASE("Walking out of the shadow dodges the smack, and the flat hand can be hit")
{
    Fight fight;
    fight.begin();
    fight.boss->startSmack(0);
    fight.run(fight.data.smackTrack + 2);
    fight.fighter().setX(320.0f); // Out from under it once the shadow stops following
    REQUIRE(fight.runUntil(0, HandState::SmackFlat));
    fight.run(3);
    CHECK(fight.fighter().getHealth() == 500);

    fight.boss->tick(pressing(Button::LS));
    fight.run(6);
    CHECK(fight.boss->getHealth() < fight.boss->getMaxHealth());
    CHECK(fight.boss->getHand(0).stagger > 0);
}

TEST_CASE("Filling a hand's stagger slumps it to the floor for a while")
{
    Fight fight;
    fight.data.staggerMax = 30;
    fight.data.staggerFrames = 100;
    fight.begin();
    fight.boss->startSmack(0);
    fight.run(fight.data.smackTrack + 2);
    fight.fighter().setX(320.0f);
    REQUIRE(fight.runUntil(0, HandState::SmackFlat));
    fight.boss->tick(pressing(Button::LS));
    fight.run(6);
    REQUIRE(fight.boss->getHand(0).state == HandState::Staggered);
    fight.run(60);
    CHECK(fight.boss->getHand(0).state == HandState::Staggered);
    fight.run(60);
    CHECK(fight.boss->getHand(0).state != HandState::Staggered);
    CHECK(fight.boss->getHand(0).stagger == 0);
}

TEST_CASE("A grab bags a grounded player, and mashing gets them out")
{
    Fight fight(200.0f);
    fight.begin();
    fight.boss->startGrab(1);
    REQUIRE(fight.runUntil(1, HandState::Holding));
    CHECK(fight.fighter().getState() == FighterState::Grabbed);
    CHECK(fight.boss->getHoldingHand() == 1);

    for (int step = 0; step < 40 && fight.boss->getHoldingHand() >= 0; ++step)
    {
        fight.boss->tick(step % 2 == 0 ? pressing(Button::LS) : InputFrame{});
    }
    CHECK(fight.boss->getHoldingHand() < 0);
    CHECK(fight.boss->getHand(1).state == HandState::Open);
    CHECK(fight.fighter().getState() != FighterState::Grabbed);
    CHECK(fight.fighter().getHealth() == 500);
}

TEST_CASE("Staying in the bag wears the player down, then slams them")
{
    Fight fight(200.0f);
    fight.begin();
    fight.boss->startGrab(1);
    REQUIRE(fight.runUntil(1, HandState::Holding));
    fight.run(fight.data.grabHoldFrames + 2);
    int seconds = fight.data.grabHoldFrames / 60;
    CHECK(fight.fighter().getHealth() == 500 - seconds * fight.data.grabDamagePerSecond - fight.data.grabSlamDamage);
    CHECK(fight.fighter().getState() == FighterState::AirHit);
}

TEST_CASE("Jumping over a grab dodges it, leaving the hand open")
{
    Fight fight(200.0f);
    fight.begin();
    fight.boss->startGrab(1);
    REQUIRE(fight.runUntil(1, HandState::GrabSweep));
    bool jumped = false;
    for (int step = 0; step < 300 && fight.boss->getHand(1).state == HandState::GrabSweep; ++step)
    {
        InputFrame input;
        if (!jumped && fight.boss->getHand(1).x - fight.fighter().getX() < 60.0f)
        {
            input.direction = 8;
            jumped = fight.fighter().isAirborne();
        }
        fight.boss->tick(input);
    }
    CHECK(jumped);
    CHECK(fight.boss->getHand(1).state == HandState::Open);
    CHECK(fight.boss->getHoldingHand() < 0);
}

TEST_CASE("A knockdown hit knocks a sweeping grab aside")
{
    Fight fight(200.0f);
    fight.begin();
    fight.boss->startGrab(1);
    REQUIRE(fight.runUntil(1, HandState::GrabSweep));
    fight.run(10);
    fight.boss->tick(pressing(Button::HS));
    fight.run(4);
    CHECK(fight.boss->getHand(1).state == HandState::Open);
}

TEST_CASE("Beating the boss withdraws the hands, ends the stage with a bonus, and a continue retries the phase")
{
    CharacterData hitter = loadCharacter(kHitter);
    StageData stage;
    REQUIRE(loadStageText(kBossStage, stage).empty());
    std::vector<StageData> stages = { stage };
    std::map<std::string, const CharacterData*> enemies;
    StageDirector director(hitter, stages, enemies);
    REQUIRE(director.isBossStage());
    for (int step = 0; step < 1000 && director.getPhase() == Phase::Intro; ++step)
    {
        director.tick(InputFrame{});
    }
    REQUIRE(director.getPhase() == Phase::BossFight);

    // Knocked out first: the continue starts the fight over at the phase's health
    director.tick(pressing(Button::LS));
    director.tick(InputFrame{});
    director.getEncounter().getArena().getFighter(Encounter::PLAYER).setHealth(0);
    director.tick(InputFrame{});
    REQUIRE(director.getPhase() == Phase::Defeated);
    for (int step = 0; step < 1000 && director.getPhase() == Phase::Defeated; ++step)
    {
        director.tick(InputFrame{});
    }
    REQUIRE(director.getPhase() == Phase::Continue);
    director.continueRun();
    CHECK(director.getPhase() == Phase::BossFight);
    CHECK(director.getBoss().getHealth() == director.getBoss().getMaxHealth());

    // Then the hands are worn down
    for (int step = 0; step < 2000 && director.getPhase() == Phase::BossFight; ++step)
    {
        director.tick(step % 2 == 0 ? pressing(Button::LS) : InputFrame{});
    }
    REQUIRE(director.getPhase() == Phase::BossDown);
    CHECK(director.getBoss().getHand(0).state == HandState::Withdrawn);
    for (int step = 0; step < 1000 && director.getPhase() == Phase::BossDown; ++step)
    {
        director.tick(InputFrame{});
    }
    REQUIRE(director.getPhase() == Phase::StageClear);
    CHECK(director.getTally().bossBonus == StageDirector::BOSS_BONUS);
}
