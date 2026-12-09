#include <doctest/doctest.h>

#include <cmath>
#include <string>
#include <vector>

#include "ending/Credits.h"
#include "ending/Dance.h"

TEST_CASE("The credits load, starting with a heading and with no lines too wide for the screen")
{
    std::vector<CreditLine> lines;
    std::string error = loadCredits(std::string(LAKE_CONFIG_DIR) + "/credits.yaml", lines);
    INFO(error);
    REQUIRE(error.empty());
    REQUIRE_FALSE(lines.empty());
    CHECK(lines.front().heading);
    for (const CreditLine& line : lines)
    {
        INFO(line.text);
        CHECK(line.text.size() <= 52);
    }
    CHECK_FALSE(loadCredits("no such file.yaml", lines).empty());
    CHECK_FALSE(lines.empty());
}

TEST_CASE("The party's energy follows the victory music, and carries on when it loops")
{
    const double bar = 4.0 / VictorySong::BEATS_PER_SECOND;
    CHECK(VictorySong::energyAt(30 * bar) == doctest::Approx(1.0f));
    CHECK(VictorySong::energyAt(38 * bar) < 0.5f);
    CHECK(VictorySong::energyAt(60 * bar) == doctest::Approx(1.0f));
    CHECK(VictorySong::energyAt(30 * bar + VictorySong::BARS * bar) == doctest::Approx(VictorySong::energyAt(30 * bar)));
    float before = VictorySong::energyAt(0.0);
    for (double seconds = 0.0; seconds < 2 * VictorySong::BARS * bar; seconds += 0.01)
    {
        float energy = VictorySong::energyAt(seconds);
        REQUIRE(std::fabs(energy - before) < 0.05f);
        before = energy;
    }
}

TEST_CASE("Dancers land on the beat and stay near their spots")
{
    for (int beat = 0; beat < 80; ++beat)
    {
        bool together = beat / 16 != 2 && beat / 16 != 4; // The wave and the spin take two beats a jump
        if (together)
        {
            CHECK(danceAt(beat, 0, 1.0f).lift == doctest::Approx(0.0f));
        }
        for (double part = 0.0; part < 1.0; part += 0.1)
        {
            for (float energy : { 0.0f, 0.3f, 0.7f, 1.0f })
            {
                DancePose pose = danceAt(beat + part, 4, energy);
                CHECK(pose.lift >= 0.0f);
                CHECK(pose.lift <= 30.0f);
                CHECK(std::fabs(pose.x) <= 14.0f);
                CHECK(pose.stretch > 0.7f);
                CHECK(pose.stretch < 1.3f);
            }
        }
    }
}

TEST_CASE("Quiet music makes for a gentler dance")
{
    float quiet = 0.0f;
    float loud = 0.0f;
    for (double beat = 0.0; beat < 16.0; beat += 0.1)
    {
        quiet = std::fmax(quiet, danceAt(beat, 0, 0.2f).lift);
        loud = std::fmax(loud, danceAt(beat, 0, 1.0f).lift);
    }
    CHECK(loud > 4.0f * quiet);
}
