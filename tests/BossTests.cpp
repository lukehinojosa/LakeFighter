#include <doctest/doctest.h>

#include <cmath>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "boss/Researcher.h"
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
  phase2:
    rest: [100000, 100000]
    transition_frames: 30
    quadrat: {every: [100000, 100000]}
    hints: ["Again"]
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
            data.phase2RestMin = 100000;
            data.phase2RestMax = 100000;
            data.quadratEveryMin = 100000;
            data.quadratEveryMax = 100000;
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

        // Holds a direction until the hand reaches this state
        void holdUntil(int hand, HandState state, int direction, int limit = 600)
        {
            InputFrame input;
            input.direction = direction;
            for (int step = 0; step < limit && boss->getHand(hand).state != state; ++step)
            {
                boss->tick(input);
            }
        }

        // Jumps once the hand comes within reach, and runs until it leaves the given state
        bool jumpOver(int hand, HandState state, float reach = 70.0f)
        {
            bool jumped = false;
            for (int step = 0; step < 600 && boss->getHand(hand).state == state; ++step)
            {
                InputFrame input;
                if (!jumped && std::abs(boss->getHand(hand).x - fighter().getX()) < reach)
                {
                    input.direction = 8;
                    jumped = fighter().isAirborne();
                }
                boss->tick(input);
            }
            return jumped;
        }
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
    CHECK(stage.boss.phase2RestMin == 100000);
    CHECK(stage.boss.phase2TransitionFrames == 30);
    REQUIRE(stage.boss.phase2Hints.size() == 1);
    CHECK(stage.boss.phase2Hints[0] == "Again");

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

    // Worn down to phase 2, then knocked out again: the continue starts phase 2 over
    for (int step = 0; step < 2000 && director.getBoss().getPhase() == 1; ++step)
    {
        director.tick(step % 2 == 0 ? pressing(Button::LS) : InputFrame{});
    }
    REQUIRE(director.getBoss().getPhase() == 2);
    director.getEncounter().getArena().getFighter(Encounter::PLAYER).setHealth(0);
    for (int step = 0; step < 1000 && director.getPhase() != Phase::Continue; ++step)
    {
        director.tick(InputFrame{});
    }
    REQUIRE(director.getPhase() == Phase::Continue);
    director.continueRun();
    CHECK(director.getBoss().getPhase() == 2);
    CHECK(director.getBoss().getHealth() == director.getBoss().getMaxHealth() / 2);

    // Then the hands are worn down
    for (int step = 0; step < 2000 && director.getPhase() == Phase::BossFight; ++step)
    {
        director.tick(step % 2 == 0 ? pressing(Button::LS) : InputFrame{});
    }
    REQUIRE(director.getPhase() == Phase::BossDown);
    CHECK(director.getBoss().getHand(0).state == HandState::Withdrawn);
    CHECK(director.getBoss().getClipboard().active);
    for (int step = 0; step < 1000 && director.getPhase() == Phase::BossDown; ++step)
    {
        director.tick(InputFrame{});
    }
    REQUIRE(director.getPhase() == Phase::StageClear);
    CHECK(director.getTally().bossBonus == StageDirector::BOSS_BONUS);
}

TEST_CASE("Below half health the hands pull up, the researcher repositions, and phase 2 starts")
{
    Fight fight;
    fight.data.health = 100;
    fight.data.phase2TransitionFrames = 60;
    fight.begin();
    REQUIRE(fight.boss->getPhase() == 1);
    fight.boss->tick(pressing(Button::LS)); // Reaches both hovering hands
    fight.run(4);
    REQUIRE(fight.boss->getPhase() == 2);
    CHECK(fight.boss->isChangingPhase());
    CHECK(fight.boss->getHand(0).state == HandState::Withdrawn);
    Rect hurt = fight.boss->getHurtbox(0);
    CHECK(hurt.right <= hurt.left);
    CHECK(fight.boss->getShakeX() != 0.0f);

    fight.run(200);
    CHECK_FALSE(fight.boss->isChangingPhase());
    CHECK(fight.boss->getHand(0).state == HandState::Hover);
    float centre = (fight.boss->getHand(0).homeX + fight.boss->getHand(1).homeX) / 2;
    CHECK(std::abs(centre - 192.0f) > 10.0f);

    fight.boss->retryPhase();
    CHECK(fight.boss->getPhase() == 2);
    CHECK(fight.boss->getHealth() == 50);
}

TEST_CASE("A low swipe hits a standing player, and jumping clears it")
{
    Fight fight(200.0f);
    fight.begin();
    fight.boss->startSwipe(0, false);
    REQUIRE(fight.runUntil(0, HandState::SwipePause));
    CHECK(fight.fighter().getHealth() == 500 - fight.data.swipeDamage);

    Fight dodge(200.0f);
    dodge.begin();
    dodge.boss->startSwipe(0, false);
    REQUIRE(dodge.runUntil(0, HandState::SwipeAcross));
    CHECK(dodge.jumpOver(0, HandState::SwipeAcross, 120.0f)); // A swipe is fast, so the jump goes early
    CHECK(dodge.boss->getHand(0).state == HandState::SwipePause);
    CHECK(dodge.fighter().getHealth() == 500);
}

TEST_CASE("A high swipe hits a standing player, and crouching ducks it")
{
    Fight fight(200.0f);
    fight.begin();
    fight.boss->startSwipe(1, true);
    REQUIRE(fight.runUntil(1, HandState::SwipePause));
    CHECK(fight.fighter().getHealth() == 500 - fight.data.swipeDamage);

    Fight duck(200.0f);
    duck.begin();
    duck.boss->startSwipe(1, true);
    duck.holdUntil(1, HandState::SwipePause, 2);
    CHECK(duck.boss->getHand(1).state == HandState::SwipePause);
    CHECK(duck.fighter().getHealth() == 500);
}

TEST_CASE("A swipe that overshoots waits on the far side, open to hits")
{
    Fight fight(200.0f);
    fight.begin();
    fight.boss->startSwipe(0, true);
    fight.holdUntil(0, HandState::SwipePause, 2);
    REQUIRE(fight.boss->getHand(0).state == HandState::SwipePause);
    CHECK(fight.boss->getHand(0).x > 300.0f);
    fight.run(10);
    fight.boss->tick(pressing(Button::LS));
    fight.run(4);
    CHECK(fight.boss->getHand(0).stagger > 0);
}

TEST_CASE("A double grab sends both hands in from opposite sides, and a jump clears both")
{
    Fight fight(192.0f);
    fight.begin();
    fight.boss->startDoubleGrab();
    CHECK(fight.boss->getHand(0).state == HandState::GrabLower);
    CHECK(fight.boss->getHand(1).state == HandState::GrabLower);
    REQUIRE(fight.runUntil(0, HandState::GrabSweep));
    CHECK(fight.boss->getHand(0).sweepDirection == 1);
    CHECK(fight.boss->getHand(1).sweepDirection == -1);
    CHECK(fight.jumpOver(0, HandState::GrabSweep));
    fight.run(60);
    CHECK(fight.boss->getHoldingHand() < 0);
    CHECK(fight.fighter().getHealth() == 500);

    // Caught, only one hand holds the player
    Fight caught(192.0f);
    caught.begin();
    caught.boss->startDoubleGrab();
    REQUIRE(caught.runUntil(0, HandState::GrabSweep));
    caught.run(120);
    int holding = caught.boss->getHoldingHand();
    REQUIRE(holding >= 0);
    CHECK(caught.boss->getHand(1 - holding).state != HandState::Holding);
}

TEST_CASE("A quadrat frame lands, hurts a player under it, and blocks walking until jumped")
{
    Fight fight(150.0f);
    fight.begin();
    fight.boss->dropQuadrat(150.0f);
    for (int step = 0; step < 200 && fight.boss->getQuadrat().state != QuadratState::Down; ++step)
    {
        fight.boss->tick(InputFrame{});
    }
    REQUIRE(fight.boss->getQuadrat().state == QuadratState::Down);
    CHECK(fight.fighter().getHealth() == 500 - fight.data.quadratDamage);

    Fight walk(150.0f);
    walk.begin();
    walk.boss->dropQuadrat(250.0f);
    for (int step = 0; step < 200 && walk.boss->getQuadrat().state != QuadratState::Down; ++step)
    {
        walk.boss->tick(InputFrame{});
    }
    InputFrame forward;
    forward.direction = 6;
    walk.run(120, forward);
    float edge = 250.0f - TransectBoss::QUADRAT_WIDTH / 2 - walk.hitter.pushboxWidth / 2;
    CHECK(walk.fighter().getX() <= edge + 0.01f);
    CHECK(walk.fighter().getX() > edge - 4.0f);
    CHECK(walk.fighter().getHealth() == 500);

    InputFrame jump;
    jump.direction = 9;
    walk.run(6, jump);
    walk.run(80, forward);
    CHECK(walk.fighter().getX() > 250.0f + TransectBoss::QUADRAT_WIDTH / 2);
}

TEST_CASE("Phase 2 drops quadrat frames on its own")
{
    Fight fight;
    fight.data.health = 100;
    fight.data.phase2TransitionFrames = 30;
    fight.data.quadratEveryMin = 50;
    fight.data.quadratEveryMax = 60;
    fight.begin();
    fight.boss->tick(pressing(Button::LS));
    fight.run(4);
    REQUIRE(fight.boss->getPhase() == 2);
    bool dropped = false;
    for (int step = 0; step < 200 && !dropped; ++step)
    {
        fight.boss->tick(InputFrame{});
        dropped = fight.boss->getQuadrat().state != QuadratState::None;
    }
    CHECK(dropped);
}

TEST_CASE("Beating the boss drops the clipboard onto the sand")
{
    Fight fight;
    fight.data.health = 40;
    fight.data.phase2At = 0.0f;
    fight.begin();
    fight.boss->tick(pressing(Button::LS));
    fight.run(4);
    REQUIRE(fight.boss->isDefeated());
    REQUIRE(fight.boss->getClipboard().active);
    CHECK_FALSE(fight.boss->getClipboard().landed);
    fight.run(120);
    CHECK(fight.boss->getClipboard().landed);
    CHECK(fight.boss->getHand(0).state == HandState::Withdrawn);
}

TEST_CASE("The researcher stands between his hands, watches the player, and makes faces at what happens")
{
    Fight fight(300.0f);
    fight.begin();
    ResearcherPose pose = researcherPoseFor(*fight.boss);
    CHECK(pose.x == doctest::Approx((fight.boss->getHand(0).homeX + fight.boss->getHand(1).homeX) / 2));
    CHECK(pose.look > 0.0f);
    CHECK(pose.face == ResearcherFace::Smile);

    fight.boss->getHand(1).sinceHit = 0;
    CHECK(researcherPoseFor(*fight.boss).face == ResearcherFace::Ouch);
    fight.boss->getHand(1).sinceHit = 1000;

    fight.boss->startSmack(0);
    pose = researcherPoseFor(*fight.boss);
    CHECK(pose.face == ResearcherFace::Focused);
    CHECK(pose.lean < 0.0f);
}

TEST_CASE("The researcher wades in from far out before his hands come, and stays put once at the shore")
{
    Fight fight;
    fight.data.wadeFrames = 90;
    fight.boss = std::make_unique<TransectBoss>(fight.arena, fight.player, fight.data, 0.0f, 384.0f, 3);
    fight.boss->start();
    CHECK(fight.boss->getResearcherDistance() == doctest::Approx(1.0f));
    fight.run(45);
    CHECK(fight.boss->getResearcherDistance() == doctest::Approx(0.5f));
    CHECK(fight.boss->getHand(0).state == HandState::Withdrawn);
    CHECK(fight.boss->getHand(1).state == HandState::Withdrawn);
    CHECK(fight.boss->getHurtbox(0).right <= fight.boss->getHurtbox(0).left);

    fight.run(45);
    CHECK(fight.boss->getResearcherDistance() == 0.0f);
    CHECK(fight.boss->getHand(0).state != HandState::Withdrawn);
    CHECK(fight.boss->getHand(0).y > 200.0f); // Reaching down from above
    CHECK(fight.boss->getResearcherX() == doctest::Approx(192.0f));
}

TEST_CASE("Ruggles digs on the far side, then runs off, and only then does the hand come back")
{
    Fight fight(150.0f);
    fight.begin();
    fight.boss->startSwipe(0, false);
    CHECK(researcherPoseFor(*fight.boss).watchingRuggles);
    CHECK(researcherPoseFor(*fight.boss).leftArmResting);
    REQUIRE(fight.runUntil(0, HandState::SwipePause));
    CHECK(fight.boss->getHand(0).x > 300.0f);
    REQUIRE(fight.runUntil(0, HandState::SwipeLeave));
    CHECK(fight.boss->getHurtbox(0).right <= fight.boss->getHurtbox(0).left);
    REQUIRE(fight.runUntil(0, HandState::Hover));
    CHECK(fight.boss->getHand(0).x == doctest::Approx(fight.boss->getHand(0).homeX).epsilon(0.05));
    CHECK(fight.boss->getHand(0).y > 200.0f); // Coming back down from above
    CHECK_FALSE(researcherPoseFor(*fight.boss).watchingRuggles);
}

TEST_CASE("Once beaten, the researcher stands dazed, then turns and wades back out")
{
    Fight fight;
    fight.data.health = 40;
    fight.data.phase2At = 0.0f;
    fight.begin();
    fight.boss->tick(pressing(Button::LS));
    fight.run(4);
    REQUIRE(fight.boss->isDefeated());
    CHECK(fight.boss->getResearcherDistance() == 0.0f);
    CHECK_FALSE(researcherPoseFor(*fight.boss).facingAway);
    fight.run(TransectBoss::LEAVE_DELAY + TransectBoss::LEAVE_FRAMES / 2);
    CHECK(researcherPoseFor(*fight.boss).facingAway);
    CHECK(fight.boss->getResearcherDistance() > 0.3f);
    fight.run(TransectBoss::LEAVE_FRAMES);
    CHECK(fight.boss->getResearcherDistance() == 1.0f);
    CHECK(TransectBoss::LEAVE_DELAY + TransectBoss::LEAVE_FRAMES <= StageDirector::BOSS_DOWN_FRAMES);
}

TEST_CASE("Hits on the boss are written down with the move and the part that was hit, for the play log")
{
    Fight fight;
    fight.data.health = 40;
    fight.data.phase2At = 0.0f;
    fight.begin();
    std::vector<Arena::Strike> seen;
    fight.boss->tick(pressing(Button::LS));
    for (int step = 0; step < 5; ++step)
    {
        seen.insert(seen.end(), fight.arena.getStrikes().begin(), fight.arena.getStrikes().end());
        fight.boss->tick(InputFrame{});
    }
    REQUIRE_FALSE(seen.empty());
    CHECK(seen[0].attacker == fight.player);
    CHECK(seen[0].target == -1);
    CHECK(seen[0].source == "stand_ls");
    CHECK(seen[0].targetName == "hand");
    CHECK(seen[0].damage > 0);
}
