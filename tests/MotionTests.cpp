#include <doctest/doctest.h>

#include <string>

#include "input/MotionParser.h"

namespace
{
    // Holds each digit for `framesEach` frames; the button lands on the last frame
    InputBuffer typed(const std::string& digits, int framesEach = 1)
    {
        InputBuffer buffer;
        for (char digit : digits)
        {
            for (int i = 0; i < framesEach; ++i)
            {
                InputFrame frame;
                frame.direction = digit - '0';
                buffer.push(frame);
            }
        }
        return buffer;
    }

    Command command(const std::string& text)
    {
        Command parsed;
        std::string error = parseCommand(text, parsed);
        REQUIRE(error.empty());
        return parsed;
    }

    void holdFor(InputBuffer& buffer, int direction, int frames)
    {
        for (int i = 0; i < frames; ++i)
        {
            InputFrame frame;
            frame.direction = direction;
            buffer.push(frame);
        }
    }
}

TEST_CASE("Command text parses motions, charges and buttons")
{
    Command fireball = command("236S");
    CHECK(fireball.motion == std::vector<int>{ 2, 3, 6 });
    CHECK(fireball.buttons == (maskOf(Button::LS) | maskOf(Button::MS) | maskOf(Button::HS)));
    CHECK_FALSE(fireball.isCharge());

    Command heavy = command("623HS");
    CHECK(heavy.buttons == maskOf(Button::HS));

    Command roll = command("[4]6S");
    CHECK(roll.isCharge());
    CHECK(roll.chargeDirection == 4);
    CHECK(roll.motion == std::vector<int>{ 6 });

    Command spiral = command("214F");
    CHECK(spiral.buttons == (maskOf(Button::LF) | maskOf(Button::MF) | maskOf(Button::HF)));

    Command parsed;
    CHECK_FALSE(parseCommand("S", parsed).empty());
    CHECK_FALSE(parseCommand("236", parsed).empty());
    CHECK_FALSE(parseCommand("236X", parsed).empty());
    CHECK_FALSE(parseCommand("[5]6S", parsed).empty());
}

TEST_CASE("Clean quarter circles, dragon punches and half circles are found")
{
    CHECK(findMotion(typed("236"), command("236S")) == 0);
    CHECK(findMotion(typed("623"), command("623S")) == 0);
    CHECK(findMotion(typed("214"), command("214F")) == 0);
    CHECK(findMotion(typed("236236"), command("236236S")) == 0);

    CHECK(findMotion(typed("214"), command("236S")) == -1);
    CHECK(findMotion(typed("236"), command("214F")) == -1);
    CHECK(findMotion(typed("236"), command("236236S")) == -1);
}

TEST_CASE("Sloppy inputs still count")
{
    CHECK(findMotion(typed("1236"), command("236S")) == 0); // Started from down-back
    CHECK(findMotion(typed("25365"), command("236S")) >= 0); // Wobbled through neutral and let go early
    CHECK(findMotion(typed("6323"), command("623S")) == 0); // Rolled through down-forward first
    CHECK(findMotion(typed("2362365"), command("236236S")) >= 0);
    CHECK(findMotion(typed("23656"), command("236S")) == 0); // Forward pressed again on the button frame
}

TEST_CASE("Inputs that are too slow or too old don't count")
{
    CHECK(findMotion(typed("236", 14), command("236S")) == -1); // Each step held far too long
    CHECK(findMotion(typed("2365555555555555"), command("236S")) == -1); // Button pressed long after the motion
    CHECK(findMotion(typed("23655555555"), command("236S")) >= 0); // Letting go of the stick before pressing is fine

    InputBuffer buffer = typed("23");
    holdFor(buffer, 5, 15);
    holdFor(buffer, 6, 2);
    CHECK(findMotion(buffer, command("236S")) == -1); // Paused in the middle
}

TEST_CASE("A forward walk into a quarter circle reads as the most recent motion")
{
    // 6 2 3 6 contains both 623 and 236: the one that finished last is what the player meant
    InputBuffer buffer = typed("6236");
    CHECK(findMotion(buffer, command("236S")) == 0);
    CHECK(findMotion(buffer, command("623S")) > 0);
}

TEST_CASE("Charge inputs need the full hold and a quick release")
{
    Command roll = command("[4]6S");

    InputBuffer charged;
    holdFor(charged, 4, 45);
    holdFor(charged, 6, 1);
    CHECK(findMotion(charged, roll) == 0);

    InputBuffer crouchCharged;
    holdFor(crouchCharged, 1, 45);
    holdFor(crouchCharged, 3, 1);
    CHECK(findMotion(crouchCharged, roll) == 0); // Down-back charges too, and down-forward releases

    InputBuffer tooShort;
    holdFor(tooShort, 4, 20);
    holdFor(tooShort, 6, 1);
    CHECK(findMotion(tooShort, roll) == -1);

    InputBuffer tooLate;
    holdFor(tooLate, 4, 45);
    holdFor(tooLate, 5, 12);
    holdFor(tooLate, 6, 1);
    CHECK(findMotion(tooLate, roll) == -1);
}
