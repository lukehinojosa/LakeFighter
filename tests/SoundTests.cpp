#include <doctest/doctest.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <regex>
#include <string>
#include <vector>

#include "audio/MusicFade.h"
#include "audio/SoundCues.h"
#include "audio/SoundSettings.h"
#include "combat/MoveData.h"
#include "ui/Menu.h"

namespace
{
    const std::string kConfig = LAKE_CONFIG_DIR;
    const std::string kAssets = LAKE_ASSET_DIR;

    CharacterData loadFighter(const std::string& name)
    {
        CharacterData data;
        std::string error = loadCharacterFile(kConfig + "/characters/" + name + ".yaml", data);
        INFO(error);
        REQUIRE(error.empty());
        return data;
    }

    InputFrame press(Button button)
    {
        InputFrame input;
        input.held = maskOf(button);
        input.pressed = maskOf(button);
        return input;
    }

    int countOf(const std::vector<std::string>& names, const std::string& name)
    {
        return (int)std::count(names.begin(), names.end(), name);
    }

    // Steps two fighters in reach of each other, gathering every sound along the way
    struct Match
    {
        CharacterData data = loadFighter("lampsilis");
        Arena arena{ data, data };
        SoundCues cues;
        std::vector<std::string> heard;

        Match()
        {
            arena.getFighter(1).setX(arena.getFighter(0).getX() + 36.0f);
            step();
        }

        void step(const InputFrame& first = InputFrame{}, const InputFrame& second = InputFrame{}, int count = 1)
        {
            for (int i = 0; i < count; ++i)
            {
                arena.tick(first, second);
                cues.watch(arena);
                std::vector<std::string> names = cues.take();
                heard.insert(heard.end(), names.begin(), names.end());
            }
        }
    };
}

TEST_CASE("Every sound has a file, and every sound the game asks for exists")
{
    SoundSettings settings;
    std::string error = loadSoundSettings(kConfig + "/sounds.yaml", settings);
    INFO(error);
    REQUIRE(error.empty());
    for (const auto& entry : settings.sounds)
    {
        INFO(entry.first);
        CHECK(std::filesystem::exists(kAssets + "/sounds/" + entry.first + ".wav"));
    }
    CHECK(settings.music.count(settings.background) == 1);
    CHECK(settings.music.count(settings.battle) == 1);
    CHECK(settings.music.count(settings.ending) == 1);
    for (const auto& entry : settings.music)
    {
        INFO(entry.first);
        CHECK(std::filesystem::exists(kAssets + "/music/" + entry.first + ".ogg"));
    }
    for (const char* name : { "lampsilis", "striker", "veliger", "lasher", "spitter", "colony", "dreissena" })
    {
        CharacterData data = loadFighter(name);
        Fighter fighter(data, 0.0f, 1);
        for (const MoveData* pMove : fighter.getCommandMoves())
        {
            if (pMove->kind != MoveKind::Throw)
            {
                INFO(name << " " << pMove->name);
                CHECK(settings.sounds.count(pMove->sound) == 1);
            }
        }
    }
    for (const char* strength : { "light", "medium", "heavy" })
    {
        CHECK(settings.sounds.count(std::string("hit_") + strength) == 1);
        CHECK(settings.sounds.count(std::string("whoosh_") + strength) == 1);
    }

    // Names written in the code
    const std::string source = kConfig + "/../src/";
    int found = 0;
    for (const char* file : { "audio/SoundCues.cpp", "audio/SoundBank.cpp", "scenes/StageScene.cpp", "scenes/SkirmishScene.cpp",
                              "scenes/TrainingScene.cpp", "scenes/MenuScenes.cpp" })
    {
        std::ifstream in(source + file);
        std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        REQUIRE_FALSE(text.empty());
        std::regex pattern("(?:add\\(|play\\(|return )\"([a-z_]+)\"");
        for (std::sregex_iterator it(text.begin(), text.end(), pattern), end; it != end; ++it)
        {
            ++found;
            INFO(file << " " << (*it)[1].str());
            CHECK(settings.sounds.count((*it)[1].str()) == 1);
        }
    }
    CHECK(found > 25);
}

TEST_CASE("An attack whooshes once and its hit sounds once")
{
    Match match;
    match.step(press(Button::LS));
    match.step(InputFrame{}, InputFrame{}, 40);
    CHECK(countOf(match.heard, "whoosh_light") == 1);
    CHECK(countOf(match.heard, "hit_light") == 1);
    CHECK(countOf(match.heard, "block") == 0);
}

TEST_CASE("Heavier attacks sound heavier")
{
    Match match;
    match.step(press(Button::HS));
    match.step(InputFrame{}, InputFrame{}, 60);
    CHECK(countOf(match.heard, "whoosh_heavy") == 1);
    CHECK(countOf(match.heard, "hit_heavy") == 1);
}

TEST_CASE("A blocked attack sounds like a block")
{
    Match match;
    InputFrame guard;
    guard.direction = 6; // Away from the attacker
    match.step(press(Button::LS), guard);
    match.step(InputFrame{}, guard, 30);
    CHECK(countOf(match.heard, "block") == 1);
    CHECK(countOf(match.heard, "hit_light") == 0);
}

TEST_CASE("A jump sounds on takeoff and landing")
{
    Match match;
    InputFrame up;
    up.direction = 8;
    match.step(up, InputFrame{}, 6);
    match.step(InputFrame{}, InputFrame{}, 60);
    CHECK(countOf(match.heard, "jump") == 1);
    CHECK(countOf(match.heard, "land") == 1);
}

TEST_CASE("Contact isn't heard again while nothing is stepping")
{
    Match match;
    match.step(press(Button::LS));
    for (int i = 0; i < 30 && countOf(match.heard, "hit_light") == 0; ++i)
    {
        match.step();
    }
    REQUIRE(countOf(match.heard, "hit_light") == 1);
    for (int i = 0; i < 10; ++i)
    {
        match.cues.watch(match.arena);
    }
    CHECK(match.cues.take().empty());
}

TEST_CASE("The stage's moments and the boss have sounds, and a reset starts over")
{
    CharacterData player = loadFighter("lampsilis");
    StageData stage;
    REQUIRE(loadStageFile(kConfig + "/stages/stage4.yaml", stage).empty());
    stage.boss.grabChance = 0.0f;
    std::vector<StageData> stages = { stage };
    StageDirector director(player, stages, std::map<std::string, const CharacterData*>{});
    SoundCues cues;
    cues.watch(director);
    CHECK(cues.take().empty()); // The battle music is its entrance
    director.tick(InputFrame{});
    cues.watch(director);
    CHECK(cues.take().empty());

    bool fight = false;
    bool slam = false;
    for (int step = 0; step < 4000; ++step)
    {
        director.tick(InputFrame{});
        cues.watch(director);
        std::vector<std::string> names = cues.take();
        fight = fight || countOf(names, "fight") > 0;
        slam = slam || countOf(names, "boss_slam") > 0;
    }
    CHECK(fight);
    CHECK(slam);

    StageData shore;
    REQUIRE(loadStageFile(kConfig + "/stages/stage1.yaml", shore).empty());
    std::map<std::string, CharacterData> enemies;
    std::map<std::string, const CharacterData*> lookup;
    for (const char* name : { "striker", "veliger", "lasher", "spitter", "colony", "dreissena" })
    {
        enemies[name] = loadFighter(name);
        lookup[name] = &enemies[name];
    }
    std::vector<StageData> shores = { shore };
    StageDirector first(player, shores, lookup);
    for (int i = 0; i < 2; ++i)
    {
        cues.reset();
        first.start();
        cues.watch(first);
        CHECK(countOf(cues.take(), "stage_start") == 1);
        CHECK(musicMoodFor(first) == MusicMood::Background);
    }
}

TEST_CASE("Menus report moving and choosing once each")
{
    Menu menu;
    menu.addAction("One", []() {});
    menu.addAction("Two", []() {});
    MenuInput down;
    down.down = true;
    menu.update(down);
    CHECK(menu.takeFeedback() == Menu::Feedback::Moved);
    CHECK(menu.takeFeedback() == Menu::Feedback::None);
    MenuInput confirm;
    confirm.confirm = true;
    menu.update(confirm);
    CHECK(menu.takeFeedback() == Menu::Feedback::Chose);
    menu.select(menu.getSelected());
    CHECK(menu.takeFeedback() == Menu::Feedback::None);
}

TEST_CASE("Music eases down under a jingle and back up after it")
{
    MusicFade fade;
    fade.update(0.1f, 0.4f);
    CHECK(fade.getLevel() == doctest::Approx(1.0f));

    fade.duck(1.0f);
    fade.duck(0.2f); // A shorter jingle on top
    fade.update(0.05f, 0.4f);
    CHECK(fade.getLevel() < 1.0f);
    CHECK(fade.getLevel() > 0.4f);
    for (int i = 0; i < 8; ++i)
    {
        fade.update(0.1f, 0.4f);
    }
    CHECK(fade.getLevel() == doctest::Approx(0.4f));
    for (int i = 0; i < 20; ++i)
    {
        fade.update(0.1f, 0.4f);
    }
    CHECK(fade.getLevel() == doctest::Approx(1.0f));
}

TEST_CASE("Music fades out before another track starts")
{
    MusicFade fade;
    fade.leaveTrack();
    fade.update(0.5f, 1.0f);
    CHECK(fade.getLevel() < 1.0f);
    CHECK_FALSE(fade.isTrackOver());
    fade.update(0.6f, 1.0f);
    CHECK(fade.isTrackOver());
    CHECK(fade.getLevel() == doctest::Approx(0.0f));

    fade.startTrack();
    CHECK_FALSE(fade.isTrackOver());
    CHECK(fade.getLevel() == doctest::Approx(1.0f));
}

TEST_CASE("Beating the boss leaves the jingles out for the ending music")
{
    CharacterData player = loadFighter("lampsilis");
    StageData stage;
    REQUIRE(loadStageFile(kConfig + "/stages/stage4.yaml", stage).empty());
    stage.boss.grabChance = 0.0f;
    stage.boss.health = 1;
    std::vector<StageData> stages = { stage };
    StageDirector director(player, stages, std::map<std::string, const CharacterData*>{});
    SoundCues cues;
    std::vector<std::string> heard;
    bool bossDown = false;
    CHECK(musicMoodFor(director) == MusicMood::Battle);
    for (int step = 0; step < 8000 && director.getPhase() != StageDirector::Phase::Complete; ++step)
    {
        director.getEncounter().getArena().getFighter(Encounter::PLAYER).setHealth(1000);
        director.tick(step % 20 == 0 ? press(Button::HS) : InputFrame{});
        bossDown = bossDown || director.getPhase() == StageDirector::Phase::BossDown;
        cues.watch(director);
        std::vector<std::string> names = cues.take();
        heard.insert(heard.end(), names.begin(), names.end());
    }
    CHECK(bossDown);
    CHECK(musicMoodFor(director) == MusicMood::Ending);
    CHECK(director.getPhase() == StageDirector::Phase::Complete);
    CHECK(countOf(heard, "stage_clear") == 0);
    CHECK(countOf(heard, "victory") == 0);
}
