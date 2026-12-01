#include <doctest/doctest.h>

#include "ui/Menu.h"

namespace
{
    MenuInput only(bool MenuInput::*field)
    {
        MenuInput input;
        input.*field = true;
        return input;
    }
}

TEST_CASE("Menu selection moves and wraps around both ends")
{
    Menu menu;
    menu.addAction("One", nullptr);
    menu.addAction("Two", nullptr);
    menu.addAction("Three", nullptr);
    CHECK(menu.getSelected() == 0);

    menu.update(only(&MenuInput::down));
    CHECK(menu.getSelected() == 1);
    menu.update(only(&MenuInput::up));
    menu.update(only(&MenuInput::up));
    CHECK(menu.getSelected() == 2);
    menu.update(only(&MenuInput::down));
    CHECK(menu.getSelected() == 0);
}

TEST_CASE("Confirm runs actions and flips toggles")
{
    int runs = 0;
    bool flag = false;
    Menu menu;
    menu.addAction("Run", [&runs]() { ++runs; });
    menu.addToggle("Flag", &flag);

    menu.update(only(&MenuInput::confirm));
    CHECK(runs == 1);

    menu.update(only(&MenuInput::down));
    menu.update(only(&MenuInput::confirm));
    CHECK(flag);
    CHECK(menu.valueText(1) == "ON");
    menu.update(only(&MenuInput::left));
    CHECK_FALSE(flag);
    CHECK(menu.valueText(0).empty());
}

TEST_CASE("Choices cycle with left and right")
{
    int choice = 0;
    Menu menu;
    menu.addChoice("Stance", { "Stand", "Crouch", "Jump" }, &choice);

    menu.update(only(&MenuInput::right));
    CHECK(choice == 1);
    CHECK(menu.valueText(0) == "Crouch");
    menu.update(only(&MenuInput::left));
    menu.update(only(&MenuInput::left));
    CHECK(choice == 2);
    menu.activate(0);
    CHECK(choice == 0);
}

TEST_CASE("Back is reported instead of acting")
{
    int runs = 0;
    Menu menu;
    menu.addAction("Run", [&runs]() { ++runs; });
    MenuInput input;
    input.back = true;
    input.confirm = true;
    CHECK(menu.update(input) == Menu::Result::Back);
    CHECK(runs == 0);
}
