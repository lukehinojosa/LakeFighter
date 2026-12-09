#include <doctest/doctest.h>

#include <raylib.h>

#include "input/Bindings.h"
#include "input/Direction.h"
#include "input/InputBuffer.h"
#include "input/TouchControls.h"
#include "input/InputHistory.h"

TEST_CASE("Digital directions use numpad notation")
{
    CHECK(directionFromDigital(false, false, false, false) == 5);
    CHECK(directionFromDigital(false, true, false, false) == 6);
    CHECK(directionFromDigital(true, false, false, false) == 4);
    CHECK(directionFromDigital(false, false, true, false) == 8);
    CHECK(directionFromDigital(false, false, false, true) == 2);
    CHECK(directionFromDigital(false, true, false, true) == 3);
    CHECK(directionFromDigital(true, false, true, false) == 7);
}

TEST_CASE("Opposite directions cancel left and right, and up beats down")
{
    CHECK(directionFromDigital(true, true, false, false) == 5);
    CHECK(directionFromDigital(false, false, true, true) == 8);
    CHECK(directionFromDigital(true, true, false, true) == 2);
    CHECK(directionFromDigital(false, true, true, true) == 9);
}

TEST_CASE("The stick snaps to eight directions")
{
    CHECK(directionFromStick(0.0f, 0.0f) == 5);
    CHECK(directionFromStick(1.0f, 0.0f) == 6);
    CHECK(directionFromStick(-1.0f, 0.0f) == 4);
    CHECK(directionFromStick(0.0f, -1.0f) == 8); // raylib reports up as negative y
    CHECK(directionFromStick(0.0f, 1.0f) == 2);
    CHECK(directionFromStick(0.7f, 0.7f) == 3);
    CHECK(directionFromStick(-0.7f, -0.7f) == 7);
    CHECK(directionFromStick(1.0f, 0.3f) == 6); // Mostly right still reads as right
    CHECK(directionFromStick(0.3f, 1.0f) == 2);
}

TEST_CASE("Mirroring flips left and right only")
{
    CHECK(mirrorDirection(6) == 4);
    CHECK(mirrorDirection(3) == 1);
    CHECK(mirrorDirection(7) == 9);
    CHECK(mirrorDirection(8) == 8);
    CHECK(mirrorDirection(5) == 5);
    CHECK(directionX(9) == 1);
    CHECK(directionY(9) == 1);
    CHECK(directionX(1) == -1);
    CHECK(directionY(1) == -1);
}

TEST_CASE("The input buffer keeps the newest frames and forgets the oldest")
{
    InputBuffer buffer;
    CHECK(buffer.size() == 0);
    CHECK(buffer.get(0).direction == 5);

    for (int i = 0; i < InputBuffer::CAPACITY + 10; ++i)
    {
        InputFrame frame;
        frame.direction = 1 + i % 9;
        buffer.push(frame);
    }
    CHECK(buffer.size() == InputBuffer::CAPACITY);

    int newest = InputBuffer::CAPACITY + 9;
    CHECK(buffer.get(0).direction == 1 + newest % 9);
    CHECK(buffer.get(1).direction == 1 + (newest - 1) % 9);
    CHECK(buffer.get(InputBuffer::CAPACITY - 1).direction == 1 + (newest - InputBuffer::CAPACITY + 1) % 9);
    CHECK(buffer.get(InputBuffer::CAPACITY).direction == 5);

    buffer.clear();
    CHECK(buffer.size() == 0);
}

TEST_CASE("The input history starts a line on a new direction or a press")
{
    InputHistory history;
    InputFrame frame;
    history.record(frame);
    history.record(frame);
    REQUIRE(history.getEntries().size() == 1);
    CHECK(history.getEntries().front().frames == 2);

    frame.direction = 2;
    history.record(frame);
    frame.direction = 3;
    history.record(frame);
    frame.direction = 6;
    frame.pressed = maskOf(Button::LS);
    frame.held = maskOf(Button::LS);
    history.record(frame);
    REQUIRE(history.getEntries().size() == 4);
    CHECK(history.getEntries()[0].direction == 6);
    CHECK(history.getEntries()[0].pressed == maskOf(Button::LS));
    CHECK(history.getEntries()[1].direction == 3);

    // Holding the button afterwards only extends the line
    frame.pressed = 0;
    history.record(frame);
    CHECK(history.getEntries().size() == 4);
    CHECK(history.getEntries()[0].frames == 2);

    for (int i = 0; i < InputHistory::MAX_ENTRIES * 2; ++i)
    {
        frame.direction = i % 2 == 0 ? 4 : 6;
        history.record(frame);
    }
    CHECK((int)history.getEntries().size() == InputHistory::MAX_ENTRIES);
}

TEST_CASE("Binding names parse case-insensitively and skip unknown names")
{
    CHECK(keyFromName("u") == KEY_U);
    CHECK(keyFromName("Space") == KEY_SPACE);
    CHECK(keyFromName(" LEFT ") == KEY_LEFT);
    CHECK(keyFromName("7") == KEY_SEVEN);
    CHECK(keyFromName("nonsense") == KEY_NULL);

    CHECK(padButtonFromName("A") == GAMEPAD_BUTTON_RIGHT_FACE_DOWN);
    CHECK(padButtonFromName("cross") == GAMEPAD_BUTTON_RIGHT_FACE_DOWN);
    CHECK(padButtonFromName("RT") == GAMEPAD_BUTTON_RIGHT_TRIGGER_2);
    CHECK(padButtonFromName("Start") == GAMEPAD_BUTTON_MIDDLE_RIGHT);
    CHECK(padButtonFromName("Z") == GAMEPAD_BUTTON_UNKNOWN);

    std::vector<int> keys = parseKeyList("A, Left, bogus,D");
    REQUIRE(keys.size() == 3);
    CHECK(keys[0] == KEY_A);
    CHECK(keys[1] == KEY_LEFT);
    CHECK(keys[2] == KEY_D);
    CHECK(parsePadButtonList("").empty());
}

TEST_CASE("Default bindings cover every button on both keyboard and controller")
{
    Bindings bindings = Bindings::defaults();
    for (int button = 0; button < BUTTON_COUNT; ++button)
    {
        CHECK_FALSE(bindings.keys[button].empty());
        CHECK_FALSE(bindings.padButtons[button].empty());
    }
    for (int dir = 0; dir < Bindings::DIR_COUNT; ++dir)
    {
        CHECK_FALSE(bindings.directionKeys[dir].empty());
    }
}

TEST_CASE("Controller names pick the matching button labels")
{
    CHECK(padStyleFromName("Xbox Controller") == PadStyle::Xbox);
    CHECK(padStyleFromName("Wireless Xbox Controller") == PadStyle::Xbox);
    CHECK(padStyleFromName("PS4 Controller") == PadStyle::PlayStation);
    CHECK(padStyleFromName("PS5 Controller") == PadStyle::PlayStation);
    CHECK(padStyleFromName("Sony DualSense") == PadStyle::PlayStation);
    CHECK(padStyleFromName("Nintendo Switch Pro Controller") == PadStyle::Nintendo);
    CHECK(padStyleFromName("Some Generic USB Pad") == PadStyle::Xbox);
    CHECK(padStyleFromName("Wireless Controller") == PadStyle::PlayStation); // What a DualShock 4 calls itself
    CHECK(padStyleFromName("Wireless Controller (STANDARD GAMEPAD Vendor: 054c Product: 09cc)") == PadStyle::PlayStation);
}

TEST_CASE("A known USB vendor decides the labels whatever the name says")
{
    CHECK(padStyleFromVendor(0x054C, "Wireless Controller") == PadStyle::PlayStation);
    CHECK(padStyleFromVendor(0x054C, "Some Emulated Pad") == PadStyle::PlayStation);
    CHECK(padStyleFromVendor(0x057E, "Pro Controller") == PadStyle::Nintendo);
    CHECK(padStyleFromVendor(0x045E, "Controller") == PadStyle::Xbox);
    CHECK(padStyleFromVendor(0, "PS5 Controller") == PadStyle::PlayStation); // Unknown vendor: the name decides
}

TEST_CASE("The same button position is named for each maker")
{
    CHECK(padButtonLabel(GAMEPAD_BUTTON_RIGHT_FACE_DOWN, PadStyle::Xbox) == "A");
    CHECK(padButtonLabel(GAMEPAD_BUTTON_RIGHT_FACE_DOWN, PadStyle::Nintendo) == "B");
    CHECK(padButtonLabel(GAMEPAD_BUTTON_RIGHT_FACE_DOWN, PadStyle::PlayStation) == std::string(1, PS_CROSS));
    CHECK(padButtonLabel(GAMEPAD_BUTTON_RIGHT_FACE_LEFT, PadStyle::Nintendo) == "Y");
    CHECK(padButtonLabel(GAMEPAD_BUTTON_RIGHT_TRIGGER_1, PadStyle::PlayStation) == "R1");
    CHECK(padButtonLabel(GAMEPAD_BUTTON_RIGHT_TRIGGER_2, PadStyle::Nintendo) == "ZR");
    CHECK(padButtonLabel(GAMEPAD_BUTTON_MIDDLE_RIGHT, PadStyle::PlayStation) == "Options");
}

TEST_CASE("Touch controls: a stick under the left thumb, buttons on the right, and taps away from them")
{
    TouchControls touch;
    const float width = 844.0f;
    const float height = 390.0f;
    using Layout = TouchControls::Layout;
    touch.update({}, width, height, Layout::Fight);
    CHECK_FALSE(touch.isVisible());

    // The stick appears where the thumb lands and reads which way it is pushed
    touch.update({ { 1, 120.0f, 280.0f } }, width, height, Layout::Fight);
    CHECK(touch.isVisible());
    CHECK(touch.getDirection() == 5);
    touch.update({ { 1, 170.0f, 280.0f } }, width, height, Layout::Fight);
    CHECK(touch.getDirection() == 6);
    touch.update({ { 1, 160.0f, 320.0f } }, width, height, Layout::Fight);
    CHECK(touch.getDirection() == 3);
    touch.update({ { 1, 120.0f, 330.0f } }, width, height, Layout::Fight);
    CHECK(touch.getDirection() == 2);

    // A second finger on a button holds it alongside the stick, and lifting the stick leaves the button held
    const TouchControls::Pad* pHeavy = nullptr;
    for (const TouchControls::Pad& pad : touch.getPads())
    {
        if (pad.button == Button::HS)
        {
            pHeavy = &pad;
        }
    }
    REQUIRE(pHeavy != nullptr);
    float heavyX = pHeavy->x;
    float heavyY = pHeavy->y;
    touch.update({ { 1, 120.0f, 330.0f }, { 2, heavyX, heavyY } }, width, height, Layout::Fight);
    CHECK(touch.getHeld() == maskOf(Button::HS));
    CHECK(touch.getDirection() == 2);
    touch.update({ { 2, heavyX, heavyY } }, width, height, Layout::Fight);
    CHECK(touch.getHeld() == maskOf(Button::HS));
    CHECK(touch.getDirection() == 5);
    touch.update({}, width, height, Layout::Fight);
    CHECK(touch.getHeld() == 0);
    CHECK_FALSE(touch.wasTapped()); // Pressing a button isn't a tap

    // A quick touch away from everything is a tap; a long one isn't
    touch.update({ { 3, 420.0f, 60.0f } }, width, height, Layout::Menu);
    touch.update({}, width, height, Layout::Menu);
    CHECK(touch.wasTapped());
    CHECK(touch.getTapX() == 420.0f);
    for (int frame = 0; frame < TouchControls::TAP_FRAMES + 1; ++frame)
    {
        touch.update({ { 4, 420.0f, 60.0f } }, width, height, Layout::Menu);
    }
    touch.update({}, width, height, Layout::Menu);
    CHECK_FALSE(touch.wasTapped());

    // Menus have a d-pad that only steers from near itself, so menu items anywhere can be tapped
    touch.update({ { 5, 120.0f, 150.0f } }, width, height, Layout::Menu);
    CHECK(touch.getDirection() == 5);
    touch.update({}, width, height, Layout::Menu);
    touch.hide();
    CHECK_FALSE(touch.isVisible());
}

TEST_CASE("Dragging a finger away from the touch controls reports how far it moved, and isn't a tap")
{
    using Layout = TouchControls::Layout;
    TouchControls touch;
    float width = 800.0f;
    float height = 450.0f;
    touch.update({ { 1, 400.0f, 200.0f } }, width, height, Layout::Menu);
    CHECK(touch.getDragY() == 0.0f);
    touch.update({ { 1, 400.0f, 202.0f } }, width, height, Layout::Menu);
    CHECK(touch.getDragY() == 0.0f); // A wobble too small to be a drag
    touch.update({ { 1, 400.0f, 170.0f } }, width, height, Layout::Menu);
    CHECK(touch.getDragY() == doctest::Approx(-30.0f)); // All the way from where it was put down
    touch.update({ { 1, 400.0f, 160.0f } }, width, height, Layout::Menu);
    CHECK(touch.getDragY() == doctest::Approx(-10.0f));
    touch.update({ { 1, 400.0f, 160.0f } }, width, height, Layout::Menu);
    CHECK(touch.getDragY() == 0.0f);
    touch.update({}, width, height, Layout::Menu);
    CHECK_FALSE(touch.wasTapped());
    CHECK(touch.getDragY() == 0.0f);
}
