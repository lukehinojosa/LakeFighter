#include <doctest/doctest.h>

#include <map>
#include <string>
#include <vector>

#include "combat/Arena.h"
#include "combat/MoveData.h"
#include "fighters/EnemyAI.h"
#include "fighters/Fighter.h"
#include "stage/PlayLog.h"
#include "stage/StageData.h"
#include "stage/StageDirector.h"

namespace
{
    using Phase = StageDirector::Phase;
    using RoundResult = StageDirector::RoundResult;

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
  stand_hs:
    startup: 4
    active: 2
    recovery: 40
    damage: 10
    hitstun: 10
    blockstun: 10
    hitstop: 0
    hitboxes:
      - box: [10, 30, 10, 10]
)";

    const char* const kMussel = R"(
character:
  name: "Mussel"
  health: 100
  on_defeat: daze
ai:
  spacing: [0, 0]
  wait: [0, 0]
)";

    // Stands still, so rounds end only when a test says
    const char* const kRival = R"(
character:
  name: "Rival"
  health: 400
  on_defeat: ko
)";

    const char* const kStage = R"(
stage:
  name: "Last"
  start: 0
screens:
  - enemies: [mussel]
finale:
  rival: rival
  rounds_to_win: 2
  round_seconds: 5
)";

    // Punishes with a quick, long jab, and dashes in from afar
    const char* const kPunisher = R"(
character:
  name: "Punisher"
  health: 400
  on_defeat: ko
moves:
  stand_ls:
    startup: 3
    active: 2
    recovery: 8
    damage: 30
    hitstun: 12
    blockstun: 10
    hitboxes:
      - box: [10, 30, 60, 10]
ai:
  spacing: [0, 40]
  punish: stand_ls
  punish_range: [0, 80]
  dash_chance: 1
)";

    CharacterData loadCharacter(const char* text)
    {
        CharacterData data;
        std::string error = loadCharacterText(text, data);
        INFO(error);
        REQUIRE(error.empty());
        return data;
    }

    StageData loadStage(const char* text)
    {
        StageData data;
        std::string error = loadStageText(text, data);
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

    void tickAndLog(StageDirector& director, const InputFrame& input, PlayLog* pLog)
    {
        director.tick(input);
        if (pLog != nullptr)
        {
            pLog->observe(director);
        }
    }

    void runUntilChange(StageDirector& director, int limit, PlayLog* pLog = nullptr)
    {
        Phase start = director.getPhase();
        for (int step = 0; step < limit && director.getPhase() == start; ++step)
        {
            tickAndLog(director, InputFrame{}, pLog);
        }
    }

    // Plays the one screen of the stage until it's clear
    void clearScreen(StageDirector& director, PlayLog* pLog = nullptr)
    {
        for (int step = 0; step < 3000 && director.getPhase() == Phase::Fighting; ++step)
        {
            Arena& arena = director.getEncounter().getArena();
            Fighter& player = arena.getFighter(Encounter::PLAYER);
            for (int slot = 1; slot < arena.getSlotCount(); ++slot)
            {
                if (!arena.isActive(slot))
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
            tickAndLog(director, free && step % 2 == 0 ? pressing(Button::LS) : InputFrame{}, pLog);
        }
    }

    Fighter& rivalOf(StageDirector& director)
    {
        return director.getEncounter().getArena().getFighter(director.getRivalSlot());
    }

    Fighter& playerOf(StageDirector& director)
    {
        return director.getEncounter().getArena().getFighter(Encounter::PLAYER);
    }

    struct Fixture
    {
        CharacterData player = loadCharacter(kHitter);
        CharacterData mussel = loadCharacter(kMussel);
        CharacterData rival = loadCharacter(kRival);
        std::vector<StageData> stages = { loadStage(kStage) };
        std::map<std::string, const CharacterData*> enemies = { { "mussel", &mussel }, { "rival", &rival } };
    };

    // Into the first round of the finale, ready to fight
    void reachFinale(StageDirector& director)
    {
        runUntilChange(director, 1000);
        clearScreen(director);
        REQUIRE(director.getPhase() == Phase::RoundIntro);
        REQUIRE(director.isInDuel());
        runUntilChange(director, 1000);
        REQUIRE(director.getPhase() == Phase::Dueling);
    }
}

TEST_CASE("Clearing the last screen of a stage with a finale starts a match of rounds")
{
    Fixture fixture;
    StageDirector director(fixture.player, fixture.stages, fixture.enemies);
    reachFinale(director);
    CHECK(director.getRound() == 1);
    CHECK(rivalOf(director).getData().name == "Rival");
    CHECK(rivalOf(director).getX() > playerOf(director).getX());

    playerOf(director).setHealth(200);
    rivalOf(director).setHealth(0);
    director.tick(InputFrame{});
    REQUIRE(director.getPhase() == Phase::RoundOver);
    CHECK(director.getRoundResult() == RoundResult::PlayerWon);
    CHECK(director.getPlayerWins() == 1);

    runUntilChange(director, 1000);
    REQUIRE(director.getPhase() == Phase::RoundIntro);
    CHECK(director.getRound() == 2);
    CHECK(playerOf(director).getHealth() == playerOf(director).getMaxHealth());
    CHECK(rivalOf(director).getHealth() == rivalOf(director).getMaxHealth());

    runUntilChange(director, 1000);
    rivalOf(director).setHealth(0);
    director.tick(InputFrame{});
    runUntilChange(director, 1000);
    REQUIRE(director.getPhase() == Phase::StageClear);
    CHECK(director.getTally().rivalBonus == 2 * StageDirector::ROUND_BONUS);
    CHECK_FALSE(director.isInDuel());
}

TEST_CASE("When the round timer runs out, the bigger share of health left takes it")
{
    Fixture fixture;
    StageDirector director(fixture.player, fixture.stages, fixture.enemies);
    reachFinale(director);
    CHECK(director.getRoundSecondsLeft() == 5);
    rivalOf(director).setHealth(100);
    runUntilChange(director, 400);
    REQUIRE(director.getPhase() == Phase::RoundOver);
    CHECK(director.wasTimeUp());
    CHECK(director.getRoundResult() == RoundResult::PlayerWon);
}

TEST_CASE("Losing the match offers a continue that starts it over from the first round")
{
    Fixture fixture;
    StageDirector director(fixture.player, fixture.stages, fixture.enemies);
    reachFinale(director);
    for (int round = 0; round < 2; ++round)
    {
        playerOf(director).setHealth(0);
        director.tick(InputFrame{});
        REQUIRE(director.getPhase() == Phase::RoundOver);
        CHECK(director.getRoundResult() == RoundResult::RivalWon);
        runUntilChange(director, 1000);
        if (round == 0)
        {
            runUntilChange(director, 1000);
        }
    }
    REQUIRE(director.getPhase() == Phase::Defeated);
    runUntilChange(director, 1000);
    REQUIRE(director.getPhase() == Phase::Continue);
    director.continueRun();
    CHECK(director.getPhase() == Phase::RoundIntro);
    CHECK(director.getRound() == 1);
    CHECK(director.getRivalWins() == 0);
    CHECK(director.isInDuel());
}

TEST_CASE("The rival punishes a move left open in recovery")
{
    CharacterData hitter = loadCharacter(kHitter);
    CharacterData punisher = loadCharacter(kPunisher);
    Arena arena(Arena::Settings{});
    arena.addFighter(hitter, 500.0f, 1, 0);
    int rival = arena.addFighter(punisher, 560.0f, -1, 1);
    AiTier tier;
    tier.reaction = 0;
    tier.aggression = 0.0f;
    tier.blockChance = 0.0f;
    tier.punishChance = 1.0f;
    EnemyAI brain(tier, 9);

    std::vector<InputFrame> inputs(2);
    inputs[0] = pressing(Button::HS);
    inputs[rival] = brain.think(arena, rival, true);
    arena.tick(inputs);
    bool punished = false;
    for (int step = 0; step < 40 && !punished; ++step)
    {
        inputs[0] = InputFrame{};
        inputs[rival] = brain.think(arena, rival, true);
        arena.tick(inputs);
        const MoveData* pMove = arena.getFighter(rival).getCurrentMove();
        punished = pMove != nullptr && pMove->name == "stand_ls";
    }
    CHECK(punished);
}

TEST_CASE("The rival dashes in from afar")
{
    CharacterData hitter = loadCharacter(kHitter);
    CharacterData punisher = loadCharacter(kPunisher);
    Arena arena(Arena::Settings{});
    arena.addFighter(hitter, 400.0f, 1, 0);
    int rival = arena.addFighter(punisher, 700.0f, -1, 1);
    AiTier tier;
    tier.reaction = 0;
    EnemyAI brain(tier, 4);
    bool dashed = false;
    for (int step = 0; step < 30 && !dashed; ++step)
    {
        std::vector<InputFrame> inputs(2);
        inputs[rival] = brain.think(arena, rival, true);
        arena.tick(inputs);
        dashed = arena.getFighter(rival).getState() == FighterState::Dash;
    }
    CHECK(dashed);
}

TEST_CASE("The play log keeps the last screen's mussels and health, though the duel refills health as it starts")
{
    Fixture fixture;
    StageDirector director(fixture.player, fixture.stages, fixture.enemies);
    PlayLog log;
    runUntilChange(director, 1000, &log);
    playerOf(director).setHealth(400);
    clearScreen(director, &log);
    REQUIRE(director.getPhase() == Phase::RoundIntro);
    REQUIRE_FALSE(log.getParts().empty());
    const PlayLog::Part& screen = log.getParts().back();
    CHECK(screen.outcome == "cleared");
    CHECK(screen.collected > 0);
    CHECK(screen.healthEnd < playerOf(director).getMaxHealth());
}
