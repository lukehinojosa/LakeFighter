#include <doctest/doctest.h>

#include <cmath>
#include <set>
#include <string>

#include "combat/Arena.h"
#include "combat/MoveData.h"
#include "fighters/Fighter.h"
#include "fighters/SenseiAI.h"

namespace
{
    const std::string kConfig = LAKE_CONFIG_DIR;

    CharacterData lampsilis()
    {
        CharacterData data;
        std::string error = loadCharacterFile(kConfig + "/characters/lampsilis.yaml", data);
        REQUIRE(error.empty());
        return data;
    }
}

TEST_CASE("The sensei walks in and shows each chosen move in turn")
{
    CharacterData data = lampsilis();
    Arena arena(data, data);
    SenseiAI sensei(7);
    sensei.setChoices({ { "stand_hs" }, { "glochidia_burst_ls", "glochidia_burst_ms", "glochidia_burst_hs" }, {} });
    sensei.setInterval(40);
    sensei.reset();
    std::set<std::string> shown;
    for (int frame = 0; frame < 900; ++frame)
    {
        arena.getFighter(1).setMeter(Fighter::METER_MAX);
        arena.tick(InputFrame{}, sensei.think(arena, 1));
        const MoveData* pMove = arena.getFighter(1).getCurrentMove();
        if (pMove != nullptr)
        {
            shown.insert(pMove->name.rfind("glochidia_burst", 0) == 0 ? "glochidia_burst" : pMove->name);
        }
    }
    CHECK(shown.count("stand_hs") == 1);
    CHECK(shown.count("glochidia_burst") == 1);
    CHECK(shown.size() == 2);
}

TEST_CASE("With nothing chosen the sensei only defends, guarding most attacks but not every one")
{
    CharacterData data = lampsilis();
    Arena arena(data, data);
    SenseiAI sensei(11);
    sensei.reset();
    int full = arena.getFighter(0).getHealth();
    int blocks = 0;
    int hits = 0;
    FighterState last = FighterState::Idle;
    for (int frame = 0; frame < 6000; ++frame)
    {
        const Fighter& player = arena.getFighter(0);
        const Fighter& me = arena.getFighter(1);
        InputFrame input;
        float distance = std::fabs(me.getX() - player.getX());
        int forward = me.getX() > player.getX() ? 6 : 4;
        if (distance > 50.0f)
        {
            input.direction = forward;
        }
        else if (frame % 45 == 0)
        {
            Button button = (frame / 45) % 2 == 0 ? Button::MS : Button::LF;
            input.direction = (frame / 90) % 2 == 0 ? 5 : 2; // Standing and crouching attacks, some of them low
            input.pressed = maskOf(button);
            input.held = input.pressed;
        }
        arena.tick(input, sensei.think(arena, 1));
        arena.getFighter(0).setHealth(full);
        arena.getFighter(1).setHealth(full);
        FighterState state = arena.getFighter(1).getState();
        if (state != last && state == FighterState::Blockstun)
        {
            ++blocks;
        }
        if (state != last && (state == FighterState::Hitstun || state == FighterState::AirHit))
        {
            ++hits;
        }
        CHECK(arena.getFighter(1).getCurrentMove() == nullptr);
        last = state;
    }
    CHECK(blocks > hits);
    CHECK(hits > 0);
}

TEST_CASE("The sensei can show charge moves and the super")
{
    CharacterData data = lampsilis();
    for (const char* move : { "shell_roll_ms", "lure_frenzy", "siphon_spiral_lf", "undertow_rise_hs", "throw", "jump_hf" })
    {
        CAPTURE(move);
        Arena arena(data, data);
        SenseiAI sensei(3);
        sensei.setChoices({ { move } });
        sensei.setInterval(30);
        sensei.reset();
        bool seen = false;
        for (int frame = 0; frame < 600 && !seen; ++frame)
        {
            arena.getFighter(1).setMeter(Fighter::METER_MAX);
            arena.tick(InputFrame{}, sensei.think(arena, 1));
            const MoveData* pMove = arena.getFighter(1).getCurrentMove();
            seen = pMove != nullptr && pMove->name == move;
        }
        CHECK(seen);
    }
}
