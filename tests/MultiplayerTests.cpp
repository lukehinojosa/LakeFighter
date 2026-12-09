#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include <raylib.h>

#include "boss/TransectBoss.h"
#include "combat/Arena.h"
#include "combat/MoveData.h"
#include "input/Bindings.h"
#include "stage/Encounter.h"
#include "stage/StageData.h"
#include "stage/StageDirector.h"
#include "versus/VersusMatch.h"

namespace
{
    using Phase = StageDirector::Phase;

    // A jab that reaches across the screen both ways, so it would find a partner if it could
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
)";

    const char* const kMussel = R"(
character:
  name: "Mussel"
  health: 100
  on_defeat: daze
)";

    const char* const kStage = R"(
stage:
  name: "First"
  start: 0
  reattach_frames: 900
  collect_heal: 0
screens:
  - enemies: [mussel]
    max_on_screen: 1
  - enemies: [mussel]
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

    InputFrame walkingRight()
    {
        InputFrame input;
        input.direction = 6;
        return input;
    }

    bool contains(const std::vector<int>& list, int value)
    {
        return std::find(list.begin(), list.end(), value) != list.end();
    }

    void runUntilChange(StageDirector& director, const std::vector<InputFrame>& inputs, int limit)
    {
        Phase start = director.getPhase();
        for (int count = 0; count < limit && director.getPhase() == start; ++count)
        {
            director.tick(inputs);
        }
    }

    // P1 finishes and collects every enemy as it arrives, until the screen is cleared
    void clearScreen(StageDirector& director)
    {
        for (int count = 0; count < 6000 && director.getPhase() == Phase::Fighting; ++count)
        {
            Arena& arena = director.getEncounter().getArena();
            Fighter& player = arena.getFighter(0);
            for (int slot = 0; slot < arena.getSlotCount(); ++slot)
            {
                if (director.getEncounter().isPlayer(slot) || !arena.isActive(slot))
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
            director.tick(std::vector<InputFrame>{ free && count % 2 == 0 ? pressing(Button::LS) : InputFrame{}, InputFrame{} });
        }
    }
}

TEST_CASE("Two players share an encounter, side by side, and can't hurt each other")
{
    CharacterData hitter = loadCharacter(kHitter);
    EncounterSettings settings;
    settings.firstSpawnDelay = 100000;
    Encounter encounter(std::vector<const CharacterData*>{ &hitter, &hitter }, settings);
    REQUIRE(encounter.getPlayerCount() == 2);
    CHECK(encounter.isPlayer(0));
    CHECK(encounter.isPlayer(1));
    Arena& arena = encounter.getArena();
    CHECK(arena.getTeam(0) == arena.getTeam(1));
    CHECK(arena.getFighter(0).getX() < arena.getFighter(1).getX()); // P1 on the left

    arena.getFighter(1).setX(arena.getFighter(0).getX() + 30.0f);
    encounter.tick(std::vector<InputFrame>{ pressing(Button::LS), pressing(Button::LS) });
    for (int step = 0; step < 20; ++step)
    {
        encounter.tick(std::vector<InputFrame>{ InputFrame{}, InputFrame{} });
    }
    CHECK(arena.getFighter(0).getHealth() == 500);
    CHECK(arena.getFighter(1).getHealth() == 500);
}

TEST_CASE("The encounter is only lost once both players are down")
{
    CharacterData hitter = loadCharacter(kHitter);
    EncounterSettings settings;
    settings.firstSpawnDelay = 100000;
    Encounter encounter(std::vector<const CharacterData*>{ &hitter, &hitter }, settings);
    Arena& arena = encounter.getArena();

    arena.getFighter(0).setHealth(0);
    encounter.tick(std::vector<InputFrame>{});
    CHECK(encounter.isPlayerDown(0));
    CHECK_FALSE(encounter.isPlayerDown(1));
    CHECK_FALSE(encounter.isPlayerDefeated());

    encounter.revivePlayers(0.5f);
    CHECK(arena.getFighter(0).getHealth() == 250);
    CHECK(arena.getFighter(1).getHealth() == 500); // Standing players keep what they have

    arena.getFighter(0).setHealth(0);
    arena.getFighter(1).setHealth(0);
    encounter.tick(std::vector<InputFrame>{});
    CHECK(encounter.isPlayerDefeated());
}

TEST_CASE("Two players against two rivals: each pair faces off, partners on the same side")
{
    CharacterData hitter = loadCharacter(kHitter);
    CharacterData rival = loadCharacter(kMussel);
    Encounter encounter(std::vector<const CharacterData*>{ &hitter, &hitter }, EncounterSettings{});
    std::vector<int> rivals = encounter.startDuel(EncounterSettings{}, std::vector<const CharacterData*>{ &rival, &rival });
    REQUIRE(rivals.size() == 2);
    CHECK(rivals[0] != rivals[1]);
    const Arena& arena = encounter.getArena();
    CHECK(arena.getFighter(0).getX() < arena.getFighter(1).getX());
    for (int slot : rivals)
    {
        CHECK_FALSE(encounter.isPlayer(slot));
        CHECK(arena.getTeam(slot) != arena.getTeam(0));
        CHECK(arena.getFighter(slot).getX() > arena.getFighter(1).getX());
    }
}

TEST_CASE("In a two player run, a player who goes down sits out until the screen is cleared")
{
    CharacterData hitter = loadCharacter(kHitter);
    CharacterData mussel = loadCharacter(kMussel);
    StageData stage;
    REQUIRE(loadStageText(kStage, stage).empty());
    std::vector<StageData> stages{ stage };
    std::map<std::string, const CharacterData*> enemies{ { "mussel", &mussel } };
    StageDirector director(std::vector<const CharacterData*>{ &hitter, &hitter }, stages, enemies);
    REQUIRE(director.getPlayerCount() == 2);
    runUntilChange(director, {}, 1000);
    REQUIRE(director.getPhase() == Phase::Fighting);

    Arena& arena = director.getEncounter().getArena();
    CHECK(arena.getFighter(0).getX() < arena.getFighter(1).getX()); // P1 on the left
    arena.getFighter(1).setHealth(0);
    director.tick(std::vector<InputFrame>{});
    CHECK(director.getPhase() == Phase::Fighting); // P1 is still up

    clearScreen(director);
    REQUIRE(director.getPhase() != Phase::Fighting);
    CHECK(director.getPhase() != Phase::Defeated);
    CHECK(director.getEncounter().getArena().getFighter(1).getHealth() > 0);

    runUntilChange(director, { walkingRight(), walkingRight() }, 2000);
    REQUIRE(director.getScreenIndex() == 1);
    Arena& next = director.getEncounter().getArena();
    next.getFighter(0).setHealth(0);
    next.getFighter(1).setHealth(0);
    director.tick(std::vector<InputFrame>{});
    CHECK(director.getPhase() == Phase::Defeated);
}

TEST_CASE("The boss's smack goes after the nearer player, and catches both if they stand together")
{
    CharacterData hitter = loadCharacter(kHitter);
    BossData data;
    data.restMin = data.restMax = data.phase2RestMin = data.phase2RestMax = 100000;
    data.quadratEveryMin = data.quadratEveryMax = 100000;

    auto makeFight = [&](Arena& arena, float firstX, float secondX) {
        arena.addFighter(hitter, firstX, 1, 0);
        arena.addFighter(hitter, secondX, 1, 0);
        arena.setBounds(8.0f, 376.0f);
        auto boss = std::make_unique<TransectBoss>(arena, std::vector<int>{ 0, 1 }, data, 0.0f, 384.0f, 3);
        for (int step = 0; step < 60; ++step)
        {
            boss->tick(std::vector<InputFrame>{});
        }
        return boss;
    };
    auto smack = [](TransectBoss& boss) {
        boss.startSmack(0);
        for (int step = 0; step < 600 && boss.getHand(0).state != HandState::SmackFlat; ++step)
        {
            boss.tick(std::vector<InputFrame>{});
        }
        REQUIRE(boss.getHand(0).state == HandState::SmackFlat);
        for (int step = 0; step < 3; ++step)
        {
            boss.tick(std::vector<InputFrame>{});
        }
    };

    {
        Arena arena{ Arena::Settings{ 1.0e6f, 0.0f, 120.0f } };
        auto boss = makeFight(arena, 150.0f, 160.0f);
        smack(*boss);
        CHECK(arena.getFighter(0).getHealth() < 500);
        CHECK(arena.getFighter(1).getHealth() < 500);
    }
    {
        Arena arena{ Arena::Settings{ 1.0e6f, 0.0f, 120.0f } };
        auto boss = makeFight(arena, 40.0f, 340.0f);
        float handX = boss->getHand(0).x;
        int nearer = std::abs(handX - 40.0f) < std::abs(handX - 340.0f) ? 0 : 1;
        smack(*boss);
        CHECK(arena.getFighter(nearer).getHealth() < 500);
        CHECK(arena.getFighter(1 - nearer).getHealth() == 500);
    }
    {
        Arena arena{ Arena::Settings{ 1.0e6f, 0.0f, 120.0f } };
        auto boss = makeFight(arena, 40.0f, 340.0f);
        float handX = boss->getHand(0).x;
        int nearer = std::abs(handX - 40.0f) < std::abs(handX - 340.0f) ? 0 : 1;
        arena.getFighter(nearer).setHealth(0); // A downed player is no target
        smack(*boss);
        CHECK(arena.getFighter(1 - nearer).getHealth() < 500);
    }
}

TEST_CASE("A 1v1 match puts P1 on the left and goes to whoever takes three rounds")
{
    CharacterData hitter = loadCharacter(kHitter);
    VersusMatch match(hitter, hitter);
    match.start();
    Arena& arena = match.getArena();
    CHECK(arena.getFighter(0).getX() < arena.getFighter(1).getX());
    CHECK(arena.getTeam(0) != arena.getTeam(1));
    CHECK(match.getPhase() == VersusMatch::Phase::RoundIntro);

    for (int round = 0; round < VersusMatch::ROUNDS_TO_WIN; ++round)
    {
        for (int step = 0; step < 1000 && match.getPhase() != VersusMatch::Phase::Fighting; ++step)
        {
            match.tick(InputFrame{}, InputFrame{});
        }
        REQUIRE(match.getPhase() == VersusMatch::Phase::Fighting);
        CHECK(arena.getFighter(1).getHealth() == arena.getFighter(1).getMaxHealth());
        arena.getFighter(1).setHealth(0);
        match.tick(InputFrame{}, InputFrame{});
        CHECK(match.getRoundWinner() == 0);
        CHECK(match.getWins(0) == round + 1);
    }
    for (int step = 0; step < 1000 && match.getPhase() != VersusMatch::Phase::MatchOver; ++step)
    {
        match.tick(InputFrame{}, InputFrame{});
    }
    CHECK(match.getPhase() == VersusMatch::Phase::MatchOver);
    CHECK(match.getMatchWinner() == 0);
    CHECK(match.getWins(1) == 0);
}

TEST_CASE("When time runs out in 1v1, more health left takes the round")
{
    CharacterData hitter = loadCharacter(kHitter);
    VersusMatch match(hitter, hitter);
    match.start();
    for (int step = 0; step < 1000 && match.getPhase() != VersusMatch::Phase::Fighting; ++step)
    {
        match.tick(InputFrame{}, InputFrame{});
    }
    match.getArena().getFighter(0).setHealth(100);
    for (int step = 0; step < (VersusMatch::ROUND_SECONDS + 2) * 60 && match.getPhase() == VersusMatch::Phase::Fighting; ++step)
    {
        match.tick(InputFrame{}, InputFrame{});
    }
    CHECK(match.wasTimeUp());
    CHECK(match.getRoundWinner() == 1);
    CHECK(match.getWins(1) == 1);
}

TEST_CASE("A shared keyboard splits so the two halves never share a key")
{
    Bindings left = Bindings::leftKeyboard();
    Bindings right = Bindings::rightKeyboard();
    std::vector<int> leftKeys;
    for (const auto& keys : left.keys)
    {
        leftKeys.insert(leftKeys.end(), keys.begin(), keys.end());
    }
    for (const auto& keys : left.directionKeys)
    {
        leftKeys.insert(leftKeys.end(), keys.begin(), keys.end());
    }
    auto checkNone = [&](const std::vector<int>& keys) {
        for (int key : keys)
        {
            CHECK_FALSE(contains(leftKeys, key));
        }
    };
    for (const auto& keys : right.keys)
    {
        checkNone(keys);
    }
    for (const auto& keys : right.directionKeys)
    {
        checkNone(keys);
    }
    CHECK(contains(left.directionKeys[Bindings::LEFT], KEY_A));
    CHECK(contains(right.directionKeys[Bindings::LEFT], KEY_LEFT));
    CHECK(contains(right.keys[(int)Button::LS], KEY_KP_4));
    CHECK(contains(right.keys[(int)Button::LS], KEY_I));
}

namespace
{
    // Buttons and directions that change every few frames, the same on every run, so fights go somewhere
    std::vector<InputFrame> scriptedInputs(int frame, int players)
    {
        std::vector<InputFrame> inputs(players);
        for (int player = 0; player < players; ++player)
        {
            unsigned seed = (unsigned)(frame / 7) * 2654435761u + (unsigned)player * 40503u;
            seed ^= seed >> 13;
            InputFrame& input = inputs[player];
            input.direction = 1 + (int)(seed % 9);
            if (frame % 7 == 0)
            {
                Button button = (Button)((seed >> 4) % 6);
                input.held = maskOf(button);
                input.pressed = maskOf(button);
            }
        }
        return inputs;
    }

    CharacterData loadLampsilis()
    {
        CharacterData data;
        std::string error = loadCharacterFile(std::string(LAKE_CONFIG_DIR) + "/characters/lampsilis.yaml", data);
        INFO(error);
        REQUIRE(error.empty());
        return data;
    }
}

TEST_CASE("A saved match replays exactly the same from where it was saved")
{
    CharacterData lampsilis = loadLampsilis();
    MatchRules rules;
    rules.mode = MatchRules::Mode::Lives;
    rules.lives = 2;
    VersusMatch match(std::vector<const CharacterData*>(4, &lampsilis), { 0, 0, 1, 1 }, rules);
    for (int frame = 0; frame < 400; ++frame)
    {
        match.tick(scriptedInputs(frame, 4));
    }
    VersusMatch saved = match;
    std::vector<std::uint32_t> first;
    for (int frame = 400; frame < 1000; ++frame)
    {
        match.tick(scriptedInputs(frame, 4));
        first.push_back(match.checksum());
    }
    match = saved;
    for (int frame = 400; frame < 1000; ++frame)
    {
        match.tick(scriptedInputs(frame, 4));
        REQUIRE(match.checksum() == first[frame - 400]);
    }
}

TEST_CASE("A snapshot puts another copy of the match in the same state")
{
    CharacterData lampsilis = loadLampsilis();
    VersusMatch host(lampsilis, lampsilis);
    VersusMatch guest(lampsilis, lampsilis);
    for (int frame = 0; frame < 600; ++frame)
    {
        host.tick(scriptedInputs(frame, 2));
    }
    CHECK(host.checksum() != guest.checksum());
    REQUIRE(guest.loadState(host.saveState()));
    CHECK(guest.checksum() == host.checksum());
    for (int frame = 600; frame < 900; ++frame)
    {
        host.tick(scriptedInputs(frame, 2));
        guest.tick(scriptedInputs(frame, 2));
    }
    CHECK(guest.checksum() == host.checksum());

    std::vector<std::uint8_t> broken = host.saveState();
    broken.pop_back();
    CHECK_FALSE(guest.loadState(broken));
}

TEST_CASE("Two on two with lives: knocked out players come back until their lives run out")
{
    CharacterData hitter = loadCharacter(kHitter);
    MatchRules rules;
    rules.mode = MatchRules::Mode::Lives;
    rules.lives = 2;
    rules.seconds = 0;
    VersusMatch match(std::vector<const CharacterData*>(4, &hitter), { 0, 1, 0, 1 }, rules);
    Arena& arena = match.getArena();
    CHECK(match.getSecondsLeft() == -1);
    CHECK(arena.getFighter(0).getX() < arena.getFighter(1).getX());
    CHECK(arena.getFighter(2).getX() < arena.getFighter(0).getX()); // Partners side by side, the first nearest the middle
    for (int step = 0; step < 1000 && match.getPhase() != VersusMatch::Phase::Fighting; ++step)
    {
        match.tick(std::vector<InputFrame>{});
    }

    arena.getFighter(1).setHealth(0);
    match.tick(std::vector<InputFrame>{});
    CHECK(match.getLives(1) == 1);
    CHECK(match.getRespawnFrames(1) > 0);
    for (int step = 0; step < VersusMatch::RESPAWN_FRAMES; ++step)
    {
        match.tick(std::vector<InputFrame>{});
    }
    CHECK(arena.getFighter(1).getHealth() == arena.getFighter(1).getMaxHealth());

    arena.getFighter(1).setHealth(0);
    arena.getFighter(3).setHealth(0);
    match.tick(std::vector<InputFrame>{});
    CHECK(match.isOut(1));
    CHECK(match.getPhase() == VersusMatch::Phase::Fighting); // P4 still has a life
    for (int step = 0; step < VersusMatch::RESPAWN_FRAMES; ++step)
    {
        match.tick(std::vector<InputFrame>{});
    }
    arena.getFighter(3).setHealth(0);
    match.tick(std::vector<InputFrame>{});
    CHECK(match.getPhase() == VersusMatch::Phase::RoundOver);
    CHECK(match.getRoundWinner() == 0);
    for (int step = 0; step < VersusMatch::ROUND_OVER_FRAMES; ++step)
    {
        match.tick(std::vector<InputFrame>{});
    }
    CHECK(match.getPhase() == VersusMatch::Phase::MatchOver);
    CHECK(match.getMatchWinner() == 0);
}
