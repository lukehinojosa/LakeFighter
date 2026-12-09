#include <doctest/doctest.h>

#include <map>
#include <string>
#include <vector>

#include "combat/MoveData.h"
#include "fighters/Fighter.h"
#include "stage/PlayLog.h"
#include "stage/StageData.h"
#include "stage/StageDirector.h"

namespace
{
    using Phase = StageDirector::Phase;

    // A jab that reaches across the screen and finishes anything on 1 health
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

    const char* const kMussel = R"(
character:
  name: "Mussel"
  health: 100
  on_defeat: daze
)";

    const char* const kFirstStage = R"(
stage:
  name: "First"
  start: 0
  reattach_frames: 900
  collect_heal: 0
screens:
  - enemies: [mussel]
    max_on_screen: 1
    hints: ["Hello"]
  - enemies: [mussel, mussel]
)";

    const char* const kSecondStage = R"(
stage:
  name: "Second"
  start: 1536
  heal: 0.5
  collect_heal: 0
screens:
  - enemies: [mussel]
)";

    CharacterData loadCharacter(const char* text)
    {
        CharacterData data;
        REQUIRE(loadCharacterText(text, data).empty());
        return data;
    }

    StageData loadStage(const char* text)
    {
        StageData data;
        std::string error = loadStageText(text, data);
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

    InputFrame walkingRight()
    {
        InputFrame input;
        input.direction = 6;
        return input;
    }

    Fighter& playerOf(StageDirector& director)
    {
        return director.getEncounter().getArena().getFighter(Encounter::PLAYER);
    }

    // Each tick, with the play log watching if there is one
    void tickAndLog(StageDirector& director, const InputFrame& input, PlayLog* pLog)
    {
        director.tick(input);
        if (pLog != nullptr)
        {
            pLog->observe(director);
        }
    }

    void runUntilChange(StageDirector& director, const InputFrame& input, int limit, PlayLog* pLog = nullptr)
    {
        Phase start = director.getPhase();
        for (int count = 0; count < limit && director.getPhase() == start; ++count)
        {
            tickAndLog(director, input, pLog);
        }
    }

    // Finishes every enemy as it arrives and collects it, until the screen is cleared
    void clearScreen(StageDirector& director, PlayLog* pLog = nullptr)
    {
        for (int count = 0; count < 6000 && director.getPhase() == Phase::Fighting; ++count)
        {
            Arena& arena = director.getEncounter().getArena();
            Fighter& player = arena.getFighter(Encounter::PLAYER);
            for (int slot = 0; slot < arena.getSlotCount(); ++slot)
            {
                if (slot == Encounter::PLAYER || !arena.isActive(slot))
                {
                    continue;
                }
                Fighter& enemy = arena.getFighter(slot);
                if (enemy.getState() == FighterState::Dazed)
                {
                    enemy.setX(player.getX() + 10.0f);
                }
                else if (!enemy.isDefeated())
                {
                    enemy.setHealth(1);
                    enemy.setX(player.getX() + 40.0f);
                }
            }
            bool free = player.getState() == FighterState::Idle;
            tickAndLog(director, free && count % 2 == 0 ? pressing(Button::LS) : InputFrame{}, pLog);
        }
    }

    struct Fixture
    {
        CharacterData player = loadCharacter(kHitter);
        CharacterData mussel = loadCharacter(kMussel);
        std::vector<StageData> stages = { loadStage(kFirstStage), loadStage(kSecondStage) };
        std::map<std::string, const CharacterData*> enemies = { { "mussel", &mussel } };
    };
}

TEST_CASE("Stage files read their screens, and reject what can't be played")
{
    StageData stage = loadStage(kFirstStage);
    CHECK(stage.name == "First");
    CHECK(stage.reattachFrames == 900);
    REQUIRE(stage.screens.size() == 2);
    CHECK(stage.screens[0].enemies.size() == 1);
    CHECK(stage.screens[0].hints.size() == 1);
    CHECK(stage.screens[1].enemies.size() == 2);
    CHECK(stage.screens[1].maxOnScreen == 2);

    StageData broken;
    CHECK_FALSE(loadStageText("stage:\n  name: x\nscreens:\n  - max_on_screen: 2\n", broken).empty());
    CHECK_FALSE(loadStageText("stage:\n  heal: 2\nscreens:\n  - enemies: [a]\n", broken).empty());
    CHECK_FALSE(loadStageText("screens:\n  - enemies: [a]\n", broken).empty());
}

TEST_CASE("Clearing a screen opens the way, and walking on locks the next one")
{
    Fixture fixture;
    StageDirector director(fixture.player, fixture.stages, fixture.enemies);
    CHECK(director.getPhase() == Phase::Intro);
    runUntilChange(director, InputFrame{}, 1000);
    REQUIRE(director.getPhase() == Phase::Fighting);

    playerOf(director).setHealth(321);
    clearScreen(director);
    REQUIRE(director.getPhase() == Phase::Moving);
    CHECK(director.getScore() > 0);
    CHECK(director.getCameraX() == 0.0f);

    runUntilChange(director, walkingRight(), 2000);
    REQUIRE(director.getPhase() == Phase::Fighting);
    CHECK(director.getScreenIndex() == 1);
    CHECK(director.getCameraX() == StageDirector::SCREEN_WIDTH);
    CHECK(playerOf(director).getHealth() == 321);
    CHECK(director.getEncounter().getCollected() == 0);
    CHECK(director.getTotalCollected() == 1);
}

TEST_CASE("A finished stage is tallied, and the next starts partly healed")
{
    Fixture fixture;
    StageDirector director(fixture.player, fixture.stages, fixture.enemies);
    runUntilChange(director, InputFrame{}, 1000);
    clearScreen(director);
    runUntilChange(director, walkingRight(), 2000);
    playerOf(director).setHealth(100);
    clearScreen(director);
    REQUIRE(director.getPhase() == Phase::StageClear);

    const StageTally& tally = director.getTally();
    CHECK(tally.collected == 3);
    CHECK(tally.reattached == 0);
    CHECK(tally.healthBonus == 100);
    CHECK(tally.cleanBonus == StageDirector::CLEAN_BONUS);
    CHECK(director.getScore() == tally.stageScore + tally.healthBonus + tally.cleanBonus);

    director.advance(); // Too early: the tally hasn't shown yet
    CHECK(director.getPhase() == Phase::StageClear);
    for (int step = 0; step < StageDirector::TALLY_FRAMES; ++step)
    {
        director.tick(InputFrame{});
    }
    director.advance();
    REQUIRE(director.getPhase() == Phase::Intro);
    CHECK(director.getStageIndex() == 1);
    CHECK(director.getCameraX() == 1536.0f);
    CHECK(playerOf(director).getHealth() == 350);

    runUntilChange(director, InputFrame{}, 1000);
    clearScreen(director);
    runUntilChange(director, InputFrame{}, StageDirector::STAGE_CLEAR_FRAMES + 10);
    CHECK(director.getPhase() == Phase::Complete);
    CHECK(director.getTotalCollected() == 4);
}

TEST_CASE("A run can start from a later stage, at full health with a fresh score")
{
    Fixture fixture;
    StageDirector director(fixture.player, fixture.stages, fixture.enemies);
    director.start(1);
    CHECK(director.getPhase() == Phase::Intro);
    CHECK(director.getStageIndex() == 1);
    CHECK(director.getCameraX() == 1536.0f);
    CHECK(playerOf(director).getHealth() == playerOf(director).getMaxHealth());
    CHECK(director.getScore() == 0);
    CHECK(director.getContinuesLeft() == StageDirector::CONTINUES);

    director.start(7); // Past the last stage: starts the last one
    CHECK(director.getStageIndex() == 1);
}

TEST_CASE("A knockout offers continues that restart the screen at full health")
{
    Fixture fixture;
    StageDirector director(fixture.player, fixture.stages, fixture.enemies);
    runUntilChange(director, InputFrame{}, 1000);
    clearScreen(director);
    runUntilChange(director, walkingRight(), 2000);
    REQUIRE(director.getScreenIndex() == 1);

    for (int round = 0; round < StageDirector::CONTINUES; ++round)
    {
        playerOf(director).setHealth(0);
        director.tick(InputFrame{});
        REQUIRE(director.getPhase() == Phase::Defeated);
        runUntilChange(director, InputFrame{}, 1000);
        REQUIRE(director.getPhase() == Phase::Continue);
        CHECK(director.getContinueSeconds() == 9);
        director.continueRun();
        CHECK(director.getPhase() == Phase::Fighting);
        CHECK(director.getScreenIndex() == 1);
        CHECK(playerOf(director).getHealth() == playerOf(director).getMaxHealth());
        CHECK(director.getContinuesLeft() == StageDirector::CONTINUES - 1 - round);
    }

    playerOf(director).setHealth(0);
    director.tick(InputFrame{});
    runUntilChange(director, InputFrame{}, 1000);
    CHECK(director.getPhase() == Phase::GameOver);
    CHECK(director.getTotalCollected() == 1);
}

TEST_CASE("Letting the continue count run out ends the run")
{
    Fixture fixture;
    StageDirector director(fixture.player, fixture.stages, fixture.enemies);
    runUntilChange(director, InputFrame{}, 1000);
    playerOf(director).setHealth(0);
    director.tick(InputFrame{});
    runUntilChange(director, InputFrame{}, 1000);
    REQUIRE(director.getPhase() == Phase::Continue);
    runUntilChange(director, InputFrame{}, StageDirector::CONTINUE_FRAMES + 10);
    CHECK(director.getPhase() == Phase::GameOver);

    director.start();
    CHECK(director.getPhase() == Phase::Intro);
    CHECK(director.getContinuesLeft() == StageDirector::CONTINUES);
    CHECK(director.getScore() == 0);
}

TEST_CASE("The play log writes down each screen: how it ended, the moves used and what they hit")
{
    Fixture fixture;
    StageDirector director(fixture.player, fixture.stages, fixture.enemies);
    PlayLog log;
    runUntilChange(director, InputFrame{}, 1000, &log);
    clearScreen(director, &log);
    REQUIRE(log.getParts().size() == 1);
    const PlayLog::Part& first = log.getParts()[0];
    CHECK(first.label == "Stage 1 screen 1");
    CHECK(first.outcome == "cleared");
    CHECK(first.collected == 1);
    CHECK(first.frames > 0);
    REQUIRE(first.moves.count("stand_ls") == 1);
    CHECK(first.moves.at("stand_ls").used >= 1);
    CHECK(first.moves.at("stand_ls").hits >= 1);
    CHECK(first.moves.at("stand_ls").damage > 0);

    runUntilChange(director, walkingRight(), 2000, &log);
    playerOf(director).setHealth(0);
    tickAndLog(director, InputFrame{}, &log);
    REQUIRE(log.getParts().size() == 2);
    CHECK(log.getParts()[1].outcome == "knocked out");
    CHECK(log.getKnockouts() == 1);

    runUntilChange(director, InputFrame{}, 1000, &log);
    director.continueRun();
    tickAndLog(director, InputFrame{}, &log);
    REQUIRE(log.getParts().size() == 3);
    CHECK(log.getParts()[2].attempt == 2);
    CHECK(log.getParts()[2].outcome.empty());

    std::string text = log.toText();
    CHECK(text.find("Stage 1 screen 2 (try 2): in progress") != std::string::npos);
    CHECK(text.find("stand_ls: used") != std::string::npos);
    CHECK(text.find("knocked out 1 time") != std::string::npos);
}
